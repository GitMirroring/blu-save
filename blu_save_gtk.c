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

typedef struct
{
  GtkWidget *window;
  const char *fmt;
  const char *arg;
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
  g_free (p);
  return 0;
}

#define error_popup(X, Y)                                                      \
  {                                                                            \
    error_msg *e = g_malloc (sizeof (error_msg));                              \
    e->window = window;                                                        \
    e->fmt = X;                                                                \
    e->arg = Y;                                                                \
    gdk_threads_add_idle (_error_popup, (gpointer) e);                         \
  }

int
dump_file (GtkWidget *window, BLURAY *bd, const char *rel_path,
           const char *cache_path)
{
  /* open input file */
  BD_FILE_H *fp_in = bd_open_file_dec (bd, rel_path);
  if (!fp_in)
    {
      error_popup ("failed to open %s\n", rel_path);
      return -1;
    }

  /* open output file */
  FILE *fp_out = fopen (cache_path, "wb");
  if (!fp_out)
    {
      error_popup ("failed to create cache file %s\n", cache_path);
      file_close (fp_in);
      return -1;
    }

  /* write to output file */
  const size_t buf_size = 6144 * 60;
  uint8_t buf[buf_size];
  size_t wrote = 0;
  size_t got;
  do
    {
      got = file_read (fp_in, buf, buf_size);

      /* we'll call write(fp, buf, 0) after EOF. It is used to check for
       * errors.
       */
      if (got < 0 || fwrite (buf, 1, got, fp_out) != got)
        {
          error_popup ("failed to cache file %s\n", rel_path);
          fclose (fp_out);
          file_close (fp_in);
          remove (cache_path);
          return -1;
        }
      wrote += got;
    }
  while (got > 0);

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
                  if (dump_file (window, bd, base, out))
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
          while (dir_read (dp, &ep) == 0);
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

  /* open disc */
  BLURAY *bd = bd_open (data->disc_dir, data->key_file);
  if (!bd)
    {
      error_popup ("failed to open %s\n", data->disc_dir);
    }
  else
    {
      /* dump */
      dump_dir (window, bd, "", data->out_dir);

      /* close disc */
      bd_close (bd);
    }

  g_free (data->disc_dir);
  g_free (data->out_dir);
  g_free (data->key_file);
  g_free (p);
  return NULL;
}

void
button_clicked (GtkButton *button, GtkWidget *grid)
{
  dump_data *data = g_malloc (sizeof (dump_data));

  data->window = gtk_widget_get_toplevel (grid);
  data->disc_dir = (char *) gtk_file_chooser_get_filename (
    (GtkFileChooser *) gtk_grid_get_child_at (GTK_GRID (grid), 1, 0));
  if (!data->disc_dir)
    {
      data->disc_dir = (char *) gtk_file_chooser_get_filename (
        (GtkFileChooser *) gtk_grid_get_child_at (GTK_GRID (grid), 1, 1));
    }
  if (!data->disc_dir)
    {
      g_free (data);
      return;
    }
  data->out_dir = (char *) gtk_file_chooser_get_filename (
    (GtkFileChooser *) gtk_grid_get_child_at (GTK_GRID (grid), 1, 2));
  data->key_file = (char *) gtk_file_chooser_get_filename (
    (GtkFileChooser *) gtk_grid_get_child_at (GTK_GRID (grid), 1, 3));

  g_thread_unref (g_thread_new (NULL, dump_bd, data));
}

// called when window is closed
// void
// on_window_destroy ()
//{
//  gtk_main_quit ();
//}

static void
activate (GtkApplication *app, gpointer user_data)
{
  GtkWidget *window;
  GtkWidget *grid;
  GtkWidget *label = NULL;
  GtkWidget *chooser;
  GtkWidget *button;

  window = gtk_application_window_new (app);
  gtk_window_set_title (GTK_WINDOW (window), "blu-save");
  gtk_window_set_default_size (GTK_WINDOW (window), 400, 600);
  gtk_container_set_border_width (GTK_CONTAINER (window), 5);

  grid = gtk_grid_new ();
  gtk_grid_set_row_spacing (GTK_GRID (grid), 5);
  gtk_grid_set_column_spacing (GTK_GRID (grid), 5);
  gtk_grid_set_row_homogeneous (GTK_GRID (grid), TRUE);

  static const char *labels[] = {"Read from:", "or:", "Save to:", "Key file:"};
  static const char *dialogs[]
    = {"Disc file", "Disc folder", "Output folder", "KEYDB.cfg location"};
  static const guint actions[]
    = {GTK_FILE_CHOOSER_ACTION_OPEN, GTK_FILE_CHOOSER_ACTION_SELECT_FOLDER,
       GTK_FILE_CHOOSER_ACTION_SELECT_FOLDER, GTK_FILE_CHOOSER_ACTION_OPEN};

  for (int i = 0; i < sizeof (labels) / sizeof (labels[0]); ++i)
    {
      GtkWidget *prev = label;
      label = gtk_label_new (labels[i]);
      gtk_widget_set_halign (label, GTK_ALIGN_END);

      chooser = gtk_file_chooser_button_new (dialogs[i], actions[i]);
      gtk_widget_set_hexpand (chooser, TRUE);

      gtk_grid_attach_next_to (GTK_GRID (grid), label, prev, GTK_POS_BOTTOM, 1,
                               1);
      gtk_grid_attach_next_to (GTK_GRID (grid), chooser, label, GTK_POS_RIGHT,
                               1, 1);
    }

  button = gtk_button_new_with_label ("Go");
  g_signal_connect (GTK_BUTTON (button), "clicked", G_CALLBACK (button_clicked),
                    G_OBJECT (grid));
  gtk_grid_attach_next_to (GTK_GRID (grid), button, chooser, GTK_POS_BOTTOM, 1,
                           1);

  gtk_container_add (GTK_CONTAINER (window), GTK_WIDGET (grid));
  gtk_widget_show_all (window);
}

int
main (int argc, char **argv)
{
  GtkApplication *app;
  int status;

  app = gtk_application_new ("win.tlebear.blu-save", G_APPLICATION_FLAGS_NONE);
  g_signal_connect (app, "activate", G_CALLBACK (activate), NULL);
  status = g_application_run (G_APPLICATION (app), argc, argv);
  g_object_unref (app);

  return status;
}
