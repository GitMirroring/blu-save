/*
 * bluray-dump helps you to backup your bluray discs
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

#include <gtk/gtk.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/stat.h>

#include "bluray.h"
#include "file/file.h"

typedef struct {
  GtkWidget *keyfile_fileselect;
  GtkWidget *input_folderselect;
  GtkWidget *output_folderselect;
  GtkWidget *output_box;
  GtkWidget *error_box;
} app_widgets;

int _dump_file(BD_FILE_H *fp_in, uint8_t *buf, size_t buf_size,
               const char *rel_path, const char *cache_path) {
  FILE *fp_out;
  int64_t got;

  /* check parameters are not empty */
  if (!fp_in || !cache_path || !cache_path[0]) {
    return -1;
  }

  /* output file in local filesystem */
  fp_out = fopen(cache_path, "wb");
  if (!fp_out) {
    fprintf(stderr, "error creating cache file %s\n", cache_path);
    file_close(fp_in);
    return -1;
  }

  do {
    got = file_read(fp_in, buf, buf_size);

    /* we'll call write(fp, buf, 0) after EOF. It is used to check for errors.
     */
    if (got < 0 || fwrite(buf, 1, got, fp_out) != got) {
      fprintf(stderr, "error caching file %s\n", rel_path);
      fclose(fp_out);
      file_close(fp_in);
      remove(cache_path);
      return -1;
    }
  } while (got > 0);

  fprintf(stdout, "cached %s\n", cache_path);

  fclose(fp_out);
  file_close(fp_in);
  return 0;
} // modified from disc_cache_bdrom_file function in libbluray

int dump_file(BLURAY *bd, const char *rel_path, const char *cache_path) {
  uint8_t buf[6144];
  BD_FILE_H *fp_in = bd_open_file_dec(bd, rel_path);
  return _dump_file(fp_in, buf, sizeof(buf), rel_path, cache_path);
}

int dump_dir(BLURAY *bd, const char *base_dir, const char *out_dir) {
  int ret = 0;
  char *name;
  size_t base_size = (base_dir[0] == '\0') ? 0 : strlen(base_dir) + 1 + 256;
  size_t out_size = strlen(out_dir) + 1 + 256;
  char *base = (base_size) ? malloc(base_size) : NULL;
  char *out = malloc(out_size);
  BD_DIRENT ep;
  BD_DIR_H *dp = (BD_DIR_H *)bd_open_dir(bd, base_dir);

  if (!dp) {
    fprintf(stderr, "failed to open %s\n", base_dir);
    free(out);
    if (base)
      free(base);
    return -1;
  } else if (!dir_read(dp, &ep)) {                         // non-empty dir
    mkdir(out_dir, S_IRWXU | S_IRWXG | S_IROTH | S_IXOTH); // drwxrwxr-x
    do {
      name = ep.d_name;
      snprintf(out, out_size, "%s" DIR_SEP "%s", out_dir, name);
      if (base) {
        snprintf(base, base_size, "%s" DIR_SEP "%s", base_dir, name);
        if (strstr(name, ".")) {
          ret |= dump_file(bd, base, out);
        } else {
          ret |= dump_dir(bd, base, out);
        }
      } else {
        if (strstr(name, ".")) {
          ret |= dump_file(bd, name, out);
        } else {
          ret |= dump_dir(bd, name, out);
        }
      }
    } while (!dir_read(dp, &ep));
  }
  dir_close(dp);
  free(out);
  if (base)
    free(base);
  return ret;
}

int on_execute_clicked(GtkButton *button, app_widgets *widgets) {
  BLURAY *bd;

  char *key =
      (char *)gtk_file_chooser_get_filename(widgets->keyfile_fileselect);
  char *disc_dir =
      (char *)gtk_file_chooser_get_filename(widgets->input_folderselect);
  char *out_dir =
      (char *)gtk_file_chooser_get_filename(widgets->output_folderselect);
  key = key ? key : "";
  disc_dir = disc_dir ? disc_dir : "";
  out_dir = out_dir ? out_dir : "";

  /* open disc */
  bd = bd_open(disc_dir, key);
  if (!bd) {
    fprintf(stderr, "Error opening %s\n", disc_dir);
    return -1;
  }

  /* dump */
  dump_dir(bd, "", out_dir);
  bd_close(bd);

  return 0;
}

// called when window is closed
void on_window_destroy() { gtk_main_quit(); }

int main(int argc, char **argv) {
  GtkBuilder *builder;
  GtkWidget *window;
  app_widgets *widgets = g_slice_new(app_widgets);

  gtk_init(&argc, &argv);
  builder = gtk_builder_new();
  gtk_builder_add_from_file(builder, "bluray-dump.glade", NULL);

  window = GTK_WIDGET(gtk_builder_get_object(builder, "window"));
  widgets->keyfile_fileselect =
      GTK_WIDGET(gtk_builder_get_object(builder, "keyfile_fileselect"));
  widgets->input_folderselect =
      GTK_WIDGET(gtk_builder_get_object(builder, "input_folderselect"));
  widgets->output_folderselect =
      GTK_WIDGET(gtk_builder_get_object(builder, "output_folderselect"));
  gtk_builder_connect_signals(builder, widgets);
  g_object_unref(builder);

  gtk_widget_show(window);
  gtk_main();
  g_slice_free(app_widgets, widgets);
}
