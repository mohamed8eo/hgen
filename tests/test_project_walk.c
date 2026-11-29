#define _DEFAULT_SOURCE
#define _POSIX_C_SOURCE 200809L
#include "test.h"
#include "project/project.h"
#include "project/ignore.h"

#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/stat.h>
#include <unistd.h>
#include <limits.h>

static const char *base = "build/test_project_walk_tree";

static void setup_tree(void) {
  /* Tree:
   * base/                    (has .hgen/ -> project root is base)
   *   src/
   *     a.c                  (collected)
   *     notes.txt            (ignored: not .c)
   *     vendor/
   *       v.c                (ignored: .hgenignore "vendor/")
   *     loop                 (symlink to "." -> dangling/self, skipped)
   *   build/
   *     junk.c               (ignored: default "build" rule)
   *   .hgenignore            (contains "vendor/")
   *   .hgen/                 (makes base the project root)
   */
  mkdir(base, 0755); /* ignore EEXIST */
  mkdir("build/test_project_walk_tree/src", 0755); /* ignore EEXIST */
  mkdir("build/test_project_walk_tree/src/vendor", 0755); /* ignore EEXIST */
  mkdir("build/test_project_walk_tree/build", 0755); /* ignore EEXIST */
  mkdir("build/test_project_walk_tree/.hgen", 0755); /* ignore EEXIST */

  FILE *fp;
  fp = fopen("build/test_project_walk_tree/src/a.c", "w");
  CHECK(fp != NULL);
  if (fp != NULL)
    fclose(fp);

  fp = fopen("build/test_project_walk_tree/src/notes.txt", "w");
  CHECK(fp != NULL);
  if (fp != NULL)
    fclose(fp);

  fp = fopen("build/test_project_walk_tree/src/vendor/v.c", "w");
  CHECK(fp != NULL);
  if (fp != NULL)
    fclose(fp);

  fp = fopen("build/test_project_walk_tree/build/junk.c", "w");
  CHECK(fp != NULL);
  if (fp != NULL)
    fclose(fp);

  fp = fopen("build/test_project_walk_tree/.hgenignore", "w");
  CHECK(fp != NULL);
  if (fp != NULL) {
    fputs("vendor/\nbuild\n", fp);
    fclose(fp);
  }

  /* symlink to "." from inside src/ -> points to its own parent (a real loop). */
  symlink(".", "build/test_project_walk_tree/src/loop"); /* ignore EEXIST */
}

static void teardown_tree(void) {
  remove("build/test_project_walk_tree/src/a.c");
  remove("build/test_project_walk_tree/src/notes.txt");
  remove("build/test_project_walk_tree/src/vendor/v.c");
  remove("build/test_project_walk_tree/build/junk.c");
  remove("build/test_project_walk_tree/.hgenignore");
  rmdir("build/test_project_walk_tree/src/vendor");
  rmdir("build/test_project_walk_tree/build");
  rmdir("build/test_project_walk_tree/src/loop");
  rmdir("build/test_project_walk_tree/src");
  rmdir("build/test_project_walk_tree/.hgen");
  remove("build/test_project_walk_tree/loop");
  rmdir(base);
}

/* Collect callback paths into a dynamic array. */
typedef struct {
  char **paths;
  size_t len;
  size_t cap;
} PathList;

static void collect_cb(const char *path, void *ctx) {
  PathList *pl = ctx;
  if (pl->len == pl->cap) {
    size_t ncap = pl->cap == 0 ? 4 : pl->cap * 2;
    char **tmp = realloc(pl->paths, ncap * sizeof(char *));
    if (tmp == NULL)
      return;
    pl->paths = tmp;
    pl->cap = ncap;
  }
  pl->paths[pl->len] = strdup(path);
  if (pl->paths[pl->len] != NULL)
    pl->len++;
}

static int cmp_str(const void *a, const void *b) {
  return strcmp(*(const char **)a, *(const char **)b);
}

static void free_pathlist(PathList *pl) {
  for (size_t i = 0; i < pl->len; i++)
    free(pl->paths[i]);
  free(pl->paths);
  pl->paths = NULL;
  pl->len = pl->cap = 0;
}

static void test_project_walk_collects_only_valid_c_files(void) {
  PathList pl = {NULL, 0, 0};

  /* base/.hgen/ exists, so project_find_root(base) == base. */
  char *root = project_find_root(base);
  CHECK(root != NULL);
  int rc = project_walk(base, root, collect_cb, &pl);
  free(root);
  CHECK_INT(rc, 0);

  qsort(pl.paths, pl.len, sizeof(char *), cmp_str);

  /* Only base/src/a.c should be collected:
   * - build/junk.c ignored (default "build" rule)
   * - src/notes.txt ignored (not .c)
   * - src/vendor/v.c ignored (.hgenignore "vendor/")
   * - src/loop/ symlink ignored (lstat skips symlinks)
   */
  CHECK_SIZE(pl.len, 1);
  if (pl.len >= 1) {
    CHECK_STR(pl.paths[0], "build/test_project_walk_tree/src/a.c");
  }

  free_pathlist(&pl);
}

int main(void) {
  setup_tree();
  test_project_walk_collects_only_valid_c_files();
  teardown_tree();
  TEST_REPORT("project_walk");
}
