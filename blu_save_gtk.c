/*
 * blu-save helps you to backup your bluray discs. This is the gtk version.
 * Copyright 2019 Yunxiang Li
 *
 * This program is free software: you can redistribute it and/or modify
 * it under the terms of the GNU Affero General Public License as published by
 * the Free Software Foundation, either version 3 of the License, or
 * (at your option) any later version.
 *
 * This program is distributed in the hope that it will be useful,
 * but WITHOUT ANY WARRANTY; without even the implied warranty of
 * MERCHANTABILITY or FITNESS FOR A PARTICULAR PURPOSE.  See the
 * GNU Affero General Public License for more details.
 *
 * You should have received a copy of the GNU Affero General Public License
 * along with this program.  If not, see <https://www.gnu.org/licenses/>.
 */

#include "bluray.h"
#include "file/file.h"

#include <glib.h>
#include <gtk/gtk.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/stat.h>

#define DEFAULT_OUTDIR "out"

static gboolean running = FALSE;

typedef struct
{
  GtkWidget *window;
  const char *fmt;
  char *arg;
} error_msg;

gboolean
_error_popup (gpointer p)
{
  error_msg *e = p;
  GtkWidget *dialog
    = gtk_message_dialog_new (GTK_WINDOW (e->window),
                              GTK_DIALOG_DESTROY_WITH_PARENT, GTK_MESSAGE_ERROR,
                              GTK_BUTTONS_CLOSE, e->fmt, e->arg);
  gtk_dialog_run (GTK_DIALOG (dialog));
  gtk_widget_destroy (dialog);
  g_free (e->arg);
  g_free (e);
  return 0;
}

#define error_popup(X, Y)                                                      \
  {                                                                            \
    error_msg *e = g_malloc (sizeof (error_msg));                              \
    e->window = window;                                                        \
    e->fmt = X;                                                                \
    e->arg = g_strdup (Y);                                                     \
    gdk_threads_add_idle (_error_popup, (gpointer) e);                         \
  }

int
dump_file (GtkWidget *window, BLURAY *bd, const char *rel_path,
           const char *cache_path)
{
  // open input file
  BD_FILE_H *fp_in = bd_open_file_dec (bd, rel_path);
  if (!fp_in)
    {
      error_popup ("failed to open %s\n", rel_path);
      return -1;
    }

  // open output file
  FILE *fp_out = fopen (cache_path, "wb");
  if (!fp_out)
    {
      error_popup ("failed to create cache file %s\n", cache_path);
      file_close (fp_in);
      return -1;
    }

  // write to output file
  const size_t buf_size = 6144 * 60;
  uint8_t buf[buf_size];
  size_t got;
  do
    {
      got = file_read (fp_in, buf, buf_size);

      // we'll call write(fp, buf, 0) after EOF. It is used to check for errors.
      if (got < 0 || fwrite (buf, 1, got, fp_out) != got)
        {
          error_popup ("failed to cache file %s\n", rel_path);
          fclose (fp_out);
          file_close (fp_in);
          remove (cache_path);
          return -1;
        }
    }
  while (running && got > 0);

  fclose (fp_out);
  file_close (fp_in);
  return 0;
}

int
dump_dir (GtkWidget *window, BLURAY *bd, const char *base_dir,
          const char *out_dir)
{
  BD_DIRENT ep;
  BD_DIR_H *dp = (BD_DIR_H *) bd_open_dir (bd, base_dir);

  if (dp)
    {
      if (dir_read (dp, &ep) == 0)
        { // non-empty dir
          char *base = malloc (strlen (base_dir) + 1 + 255 + 1);
          char *out = malloc (strlen (out_dir) + 1 + 255 + 1);

          mkdir (out_dir, S_IRWXU | S_IRWXG | S_IROTH | S_IXOTH); // drwxrwxr-x
          do
            {
              char *name = ep.d_name;
              if (*base_dir)
                {
                  strcpy (base, base_dir);
                  strcat (base, DIR_SEP);
                  strcat (base, name);
                }
              else
                {
                  strcpy (base, name);
                }
              if (*out_dir)
                {
                  strcpy (out, out_dir);
                  strcat (out, DIR_SEP);
                  strcat (out, name);
                }
              else
                {
                  strcpy (out, name);
                }
              if (strchr (name, '.'))
                {
                  if (strlen (name) > 2 && dump_file (window, bd, base, out))
                    {
                      free (out);
                      free (base);
                      dir_close (dp);
                      return -1;
                    }
                }
              else
                {
                  if (dump_dir (window, bd, base, out))
                    {
                      free (out);
                      free (base);
                      dir_close (dp);
                      return -1;
                    }
                }
            }
          while (running && dir_read (dp, &ep) == 0);
          free (out);
          free (base);
        }
      dir_close (dp);
    }
  else
    {
      error_popup ("failed to open %s\n", base_dir);
      return -1;
    }
  return 0;
}

typedef struct
{
  GtkWidget *window;
  char *disc_dir;
  char *out_dir;
  char *key_file;
} dump_data;

gpointer
dump_bd (gpointer p)
{
  dump_data *data = p;
  GtkWidget *window = data->window;

  // open disc
  BLURAY *bd = bd_open (data->disc_dir, data->key_file);
  if (!bd)
    {
      error_popup ("failed to open %s\n", data->disc_dir);
    }
  else
    {
      // dump
      dump_dir (window, bd, "", data->out_dir);

      // close disc
      bd_close (bd);
    }

  g_free (data->disc_dir);
  g_free (data->out_dir);
  g_free (data->key_file);
  g_free (data);
  running = FALSE;
  return NULL;
}

typedef struct
{
  GThread *worker;
  gulong handler_id;
  GtkWidget *window;
  GtkWidget *disc_file_w, *disc_dir_w, *out_dir_w, *key_file_w;
  GtkWidget *spinner, *button;
} main_data;

gboolean
reenable_button (gpointer p)
{
  if (!running)
    {
      main_data *s = p;
      g_thread_join (s->worker);
      s->worker = NULL;
      gtk_widget_hide (s->spinner);
      gtk_spinner_stop (GTK_SPINNER (s->spinner));
      g_signal_handler_unblock (GTK_BUTTON (s->button), s->handler_id);
    }
  return running;
}

void
button_clicked (GtkWidget *button, main_data *s)
{
  dump_data *data = g_malloc (sizeof (dump_data));

  data->window = s->window;

  data->disc_dir = (char *) gtk_file_chooser_get_filename (
    (GtkFileChooser *) s->disc_file_w);
  if (!data->disc_dir)
    {
      data->disc_dir = (char *) gtk_file_chooser_get_filename (
        (GtkFileChooser *) s->disc_dir_w);
      if (!data->disc_dir)
        {
          g_free (data);
          return;
        }
    }
  data->out_dir
    = (char *) gtk_file_chooser_get_filename ((GtkFileChooser *) s->out_dir_w);
  data->key_file
    = (char *) gtk_file_chooser_get_filename ((GtkFileChooser *) s->key_file_w);

  running = TRUE;
  gtk_spinner_start (GTK_SPINNER (s->spinner));
  gtk_widget_show (s->spinner);
  g_signal_handler_block (GTK_BUTTON (button), s->handler_id);
  s->worker = g_thread_new (NULL, dump_bd, data);
  gdk_threads_add_timeout_seconds (1, reenable_button, s);
}

void
on_window_destory (GThread **worker)
{
  running = FALSE;
  if (*worker)
    g_thread_join (*worker);
  gtk_main_quit ();
}

GtkWidget *
add_chooser (const char *name, const char *title, guint action, GtkWidget *grid,
             GtkWidget *prev)
{
  GtkWidget *label = gtk_label_new (name);
  gtk_widget_set_halign (label, GTK_ALIGN_END);

  GtkWidget *chooser = gtk_file_chooser_button_new (title, action);
  gtk_widget_set_hexpand (chooser, TRUE);

  gtk_grid_attach_next_to (GTK_GRID (grid), chooser, prev, GTK_POS_BOTTOM, 1,
                           1);
  gtk_grid_attach_next_to (GTK_GRID (grid), label, chooser, GTK_POS_LEFT, 1, 1);
  return chooser;
}

int
main ()
{
  const guint spacing = 8;
  const guint width = 512;
  const guint height = 0;
  const gchar *app_name = "blu-save";
  main_data s = {NULL, 0};

  gtk_init (0, NULL);

  s.window = gtk_window_new (GTK_WINDOW_TOPLEVEL);
  gtk_window_set_title (GTK_WINDOW (s.window), app_name);
  gtk_window_set_default_size (GTK_WINDOW (s.window), width, height);
  gtk_container_set_border_width (GTK_CONTAINER (s.window), spacing);

  GtkWidget *grid = gtk_grid_new ();
  gtk_grid_set_row_spacing (GTK_GRID (grid), spacing);
  gtk_grid_set_column_spacing (GTK_GRID (grid), spacing);
  gtk_grid_set_row_homogeneous (GTK_GRID (grid), TRUE);
  gtk_container_add (GTK_CONTAINER (s.window), GTK_WIDGET (grid));

  s.disc_file_w = add_chooser ("Read file:", "Disc file",
                               GTK_FILE_CHOOSER_ACTION_OPEN, grid, NULL);
  s.disc_dir_w
    = add_chooser ("or folder:", "Disc folder",
                   GTK_FILE_CHOOSER_ACTION_SELECT_FOLDER, grid, s.disc_file_w);
  s.out_dir_w
    = add_chooser ("Save to:", "Output folder",
                   GTK_FILE_CHOOSER_ACTION_SELECT_FOLDER, grid, s.disc_dir_w);
  s.key_file_w = add_chooser ("Key file:", "KEYDB.cfg (optional)",
                              GTK_FILE_CHOOSER_ACTION_OPEN, grid, s.out_dir_w);

  s.button = gtk_button_new_with_label ("Go");
  s.spinner = gtk_spinner_new ();
  gtk_grid_attach_next_to (GTK_GRID (grid), s.button, s.key_file_w,
                           GTK_POS_BOTTOM, 1, 1);
  gtk_grid_attach_next_to (GTK_GRID (grid), s.spinner, s.button, GTK_POS_LEFT,
                           1, 1);

  s.handler_id = g_signal_connect (GTK_BUTTON (s.button), "clicked",
                                   G_CALLBACK (button_clicked), &s);
  g_signal_connect (s.window, "destroy", G_CALLBACK (on_window_destory),
                    &(s.worker));

  gtk_widget_show_all (s.window);
  gtk_widget_hide (s.spinner);

  gtk_main ();

  return 0;
}
