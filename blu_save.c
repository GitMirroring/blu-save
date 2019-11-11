/*
 * blu-save helps you to backup your bluray discs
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

#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/stat.h>

#define BD_NAME_MAX 255
#define BLOCK_SIZE 6144
#define BUFF_SIZE BLOCK_SIZE * 60

int64_t total = 0;

void
dump_file (BLURAY *bd, const char *rel_path, const char *cache_path)
{
  BD_FILE_H *fp_in;
  FILE *fp_out;
  uint8_t buf[BUFF_SIZE];

  // open input file
  if (!(fp_in = bd_open_file_dec (bd, rel_path)))
    {
      fprintf (stderr, "failed to open %s\n", rel_path);
      return;
    }

  // open output file
  if (!(fp_out = fopen (cache_path, "wb")))
    {
      file_close (fp_in);
      fprintf (stderr, "failed to create cache file %s\n", cache_path);
      return;
    }

  // write to output file
  size_t wrote = 0;
  size_t got;
  do
    {
      got = file_read (fp_in, buf, sizeof (buf));

      // we'll call write(fp, buf, 0) after EOF. It is used to check for errors.
      if (got < 0 || fwrite (buf, 1, got, fp_out) != got)
        {
          remove (cache_path);
          file_close (fp_in);
          fclose (fp_out);
          fprintf (stderr, "failed to cache file %s\n", rel_path);
          return;
        }
      wrote += got;
      fprintf (stdout, "%ld MiB.\r", (wrote + total) / 1024 / 1024);
    }
  while (got > 0);

  total += wrote;
  fprintf (stdout, "cached %s, total %ld MiB.\n", rel_path,
           total / 1024 / 1024);

  file_close (fp_in);
  fclose (fp_out);
}

static size_t
new_path_size (const char *path)
{
  return strlen (path) + strlen (DIR_SEP) + BD_NAME_MAX + 1;
}

void
dump_dir (BLURAY *bd, const char *base_dir, const char *out_dir)
{
  BD_DIRENT ep;
  BD_DIR_H *dp;

  if (!(dp = (BD_DIR_H *) bd_open_dir (bd, base_dir)))
    {
      fprintf (stderr, "failed to open %s\n", base_dir);
      return;
    }

  if (dir_read (dp, &ep) == 0)
    { // non-empty dir
      char *base = malloc (new_path_size (base_dir));
      char *out = malloc (new_path_size (out_dir));

      mkdir (out_dir, S_IRWXU | S_IRWXG | S_IROTH | S_IXOTH); // drwxrwxr-x
      do
        {
          char *name = ep.d_name;
          if (*base_dir)
            strcat (strcat (strcpy (base, base_dir), DIR_SEP), name);
          else
            strcpy (base, name);

          if (*out_dir)
            strcat (strcat (strcpy (out, out_dir), DIR_SEP), name);
          else
            strcpy (out, name);

          if (strchr (name, '.'))
            {
              if (strlen (name) > 2)
                dump_file (bd, base, out);
            }
          else
            {
              dump_dir (bd, base, out);
            }
        }
      while (dir_read (dp, &ep) == 0);
      free (base);
      free (out);
    }
  dir_close (dp);
}

int
main (int argc, char *argv[])
{
  BLURAY *bd;
  char *disc_path, *out_path, *key;

  if (argc == 3)
    {
      disc_path = argv[1];
      out_path = argv[2];
      key = NULL;
    }
  else if (argc == 4)
    {
      disc_path = argv[1];
      out_path = argv[2];
      key = argv[3];
    }
  else
    {
      fprintf (stderr, "Usage: %s <disc_path> <out_path> [keyfile]\n", argv[0]);
      return -1;
    }

  if (!(bd = bd_open (disc_path, key)))
    {
      fprintf (stderr, "failed to open %s\n", argv[1]);
      return -1;
    }

  dump_dir (bd, "", out_path);

  bd_close (bd);

  return 0;
}
