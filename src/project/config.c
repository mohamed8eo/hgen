#define _POSIX_C_SOURCE 200809L

#include "config.h"
#include "project.h"

#include <ctype.h>
#include <errno.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

/* Trim leading and trailing whitespace (including CR/LF) in place. */
static char *trim(char *s) {
  while (*s != '\0' && isspace((unsigned char)*s))
    s++;

  size_t n = strlen(s);
  while (n > 0 && isspace((unsigned char)s[n - 1]))
    s[--n] = '\0';

  return s;
}

/* A header directory must stay inside the project root: no leading '/', and
   no path component may be "..". */
static int valid_header_dir(const char *dir) {
  if (dir[0] == '/')
    return 0;

  const char *part = dir;
  for (;;) {
    const char *slash = strchr(part, '/');
    size_t len = slash != NULL ? (size_t)(slash - part) : strlen(part);
    if (len == 2 && part[0] == '.' && part[1] == '.')
      return 0;
    if (slash == NULL)
      break;
    part = slash + 1;
  }

  return 1;
}

static char *config_path(const char *root) {
  int n = snprintf(NULL, 0, "%s/%s/%s", root, HGENDIR, HGENCONFIG) + 1;
  if (n < 0)
    return NULL;

  char *path = malloc((size_t)n);
  if (path == NULL)
    return NULL;

  snprintf(path, (size_t)n, "%s/%s/%s", root, HGENDIR, HGENCONFIG);
  return path;
}

int config_load(const char *root, Config *out) {
  if (out == NULL)
    return -1;

  out->header_dir = NULL;

  /* NULL root means defaults, no file access at all. */
  if (root == NULL)
    return 0;

  char *path = config_path(root);
  if (path == NULL)
    return -1;

  FILE *fp = fopen(path, "r");
  int saved_errno = errno;
  free(path);

  if (fp == NULL) {
    /* Missing file is not an error: use defaults, write nothing. */
    if (saved_errno != ENOENT) {
      errno = saved_errno;
      perror("fopen");
      return -1;
    }
    return 0;
  }

  char *line = NULL;
  size_t cap = 0;
  ssize_t len;
  int rc = 0;

  while ((len = getline(&line, &cap, fp)) != -1) {
    char *text = trim(line);

    /* Skip blank lines and comments. */
    if (text[0] == '\0' || text[0] == '#')
      continue;

    char *equals = strchr(text, '=');
    if (equals == NULL)
      continue;

    *equals = '\0';
    char *key = trim(text);
    char *value = trim(equals + 1);

    /* Unknown keys are ignored for now, so old configs stay readable. */
    if (strcmp(key, "header_dir") != 0)
      continue;

    if (value[0] == '\0') {
      free(out->header_dir);
      out->header_dir = NULL;
      continue;
    }

    if (!valid_header_dir(value)) {
      fprintf(stderr,
              "hgen: header_dir must be a relative path without '..': %s\n",
              value);
      rc = -1;
      break;
    }

    char *copy = strdup(value);
    if (copy == NULL) {
      rc = -1;
      break;
    }

    free(out->header_dir);
    out->header_dir = copy;
  }

  free(line);
  fclose(fp);

  if (rc != 0) {
    config_free(out);
    return -1;
  }
  return 0;
}

void config_free(Config *cfg) {
  if (cfg == NULL)
    return;
  free(cfg->header_dir);
  cfg->header_dir = NULL;
}
