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

typedef struct file_list_s {
    char *rel_path;
    char *cache_path;
    struct file_list_s *next;
} FILE_LIST;

FILE_LIST *walk_dir(BLURAY *bd, const char *base_dir, const char *out_dir) {
    FILE_LIST *new;
    FILE_LIST *start = NULL;
    FILE_LIST *end = NULL;
    BD_DIRENT ep;
    BD_DIR_H *dp = (BD_DIR_H *)bd_open_dir(bd, base_dir);

    if (dp) {
        if (!dir_read(dp, &ep)) { // non-empty dir
            char *base = malloc(strlen(base_dir) + !base_dir[0] + 255 + 1);
            char *out = malloc(strlen(out_dir) + !out_dir[0] + 255 + 1);

            mkdir(out_dir, S_IRWXU | S_IRWXG | S_IROTH | S_IXOTH); // drwxrwxr-x
            do {
                char *name = ep.d_name;
                if (base_dir[0]) {
                    strcpy(base, base_dir);
                    strcat(base, DIR_SEP);
                    strcat(base, name);
                } else {
                    strcpy(base, name);
                }
                if (out_dir[0]) {
                    strcpy(out, out_dir);
                    strcat(out, DIR_SEP);
                    strcat(out, name);
                } else {
                    strcpy(out, name);
                }
                if (strstr(name, ".")) {
                    new = malloc(sizeof(FILE_LIST));
                    new->rel_path = malloc(strlen(base) + 1);
                    new->cache_path = malloc(strlen(out) + 1);
                    strcpy(new->rel_path, base);
                    strcpy(new->cache_path, out);
                    new->next = NULL;
                } else {
                    new = walk_dir(bd, base, out);
                }
                if (new) {
                    if (!start) start = new;
                    if (end) end->next = new;
                    while (new->next) {
                        new = new->next;
                    }
                    end = new;
                }
            } while (!dir_read(dp, &ep));
            free(base);
            free(out);
        }
        dir_close(dp);
    } else {
        fprintf(stderr, "failed to open %s\n", base_dir);
    }
    return start;
}

typedef struct {
    BLURAY *bd;
    FILE_LIST *cur;
    BD_FILE_H *fp_in;
    FILE *fp_out;
    int64_t total;
    int64_t wrote;
} DUMP_PROGRESS;

gboolean dump_chunk(gpointer data) {
    DUMP_PROGRESS *prog = data;
    FILE_LIST *cur = prog->cur;

    while (!prog->fp_out) {
        if (!cur) {
            bd_close(prog->bd);
            free(prog);
            return G_SOURCE_REMOVE;
        }

        /* open input file */
        prog->fp_in = bd_open_file_dec(prog->bd, cur->rel_path);
        if (!prog->fp_in) {
            fprintf(stderr, "failed to open %s\n", cur->rel_path);
            prog->cur = cur->next;
            free(cur);
            cur = prog->cur;
            continue;
        }

        /* open output file */
        prog->fp_out = fopen(cur->cache_path, "wb");
        if (!prog->fp_out) {
            fprintf(stderr, "failed to create cache file %s\n",
                    cur->cache_path);
            file_close(prog->fp_in);
            prog->cur = cur->next;
            free(cur);
            cur = prog->cur;
        }
    }

    const size_t buf_size = 6144 * 60;
    uint8_t buf[buf_size];
    int64_t got = file_read(prog->fp_in, buf, buf_size);

    /* we'll call write(fp, buf, 0) after EOF. It is used to check for
     * errors.
     */
    if (got < 0 || fwrite(buf, 1, got, prog->fp_out) != got) {
        FILE_LIST *cur = prog->cur;
        fprintf(stderr, "failed to cache file %s\n", cur->rel_path);
        remove(cur->cache_path);
        prog->wrote = 0;
    } else if (got) {
        prog->wrote += got;
        fprintf(stdout, "%ld MiB.\r",
                (prog->wrote + prog->total) / 1024 / 1024);
        return G_SOURCE_CONTINUE;
    }
    prog->total += prog->wrote;
    prog->wrote = 0;
    fprintf(stdout, "cached %s, total %ld MiB.\n", cur->cache_path,
            prog->total / 1024 / 1024);
    file_close(prog->fp_in);
    prog->fp_in = NULL;
    fclose(prog->fp_out);
    prog->fp_out = NULL;
    prog->cur = cur->next;
    free(cur);
    return G_SOURCE_CONTINUE;
}

typedef struct {
    GtkWidget *keyfile_fileselect;
    GtkWidget *input_folderselect;
    GtkWidget *output_folderselect;
    GtkWidget *output_box;
    GtkWidget *error_box;
} app_widgets;

void on_execute_clicked(GtkButton *button, app_widgets *widgets) {
    char *key = (char *)gtk_file_chooser_get_filename(
        (GtkFileChooser *)widgets->keyfile_fileselect);
    char *disc_dir = (char *)gtk_file_chooser_get_filename(
        (GtkFileChooser *)widgets->input_folderselect);
    char *out_dir = (char *)gtk_file_chooser_get_filename(
        (GtkFileChooser *)widgets->output_folderselect);
    key = key ? key : "";
    disc_dir = disc_dir ? disc_dir : "";
    out_dir = out_dir ? out_dir : "";

    DUMP_PROGRESS *prog = malloc(sizeof(DUMP_PROGRESS));
    prog->fp_in = NULL;
    prog->fp_out = NULL;
    prog->total = 0;
    prog->wrote = 0;

    /* open disc */
    prog->bd = bd_open(disc_dir, key);
    if (!prog->bd) {
        fprintf(stderr, "Error opening %s\n", disc_dir);
        free(prog);
    }

    /* dump */
    prog->cur = walk_dir(prog->bd, "", out_dir);
    g_idle_add(dump_chunk, prog);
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
