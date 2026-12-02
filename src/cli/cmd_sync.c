#include "../cli/cmd_sync.h"
#include "../project/config.h"
#include "../project/project.h"
#include "../sync/sync.h"
#include <stdio.h>
#include <stdlib.h>
#include <sys/stat.h>

void on_file(const char *path, void *ctx) {
  SyncCtx *c = ctx;
  Stats *s = &c->stats;

  switch (sync_file(path, &c->opts)) {
  case SYNC_ERROR:
    s->errors++;
    break;
  case SYNC_UNCHANGED:
    s->unchanged++;
    break;
  case SYNC_CREATED:
    s->created++;
    break;
  case SYNC_UPDATED:
    s->updated++;
    break;
  case SYNC_SKIPPED:
    s->skipped++;
    break;
  }
}

int cmd_sync(const char *target, int verbose, int dry_run) {
  SyncCtx ctx = {{0}, {verbose, dry_run, NULL, NULL}};
  struct stat info;

  if (stat(target, &info) == -1) {
    perror(target);
    return EXIT_FAILURE;
  }

  int result = EXIT_SUCCESS;
  char *root = project_find_root(target);

  if (S_ISDIR(info.st_mode) && root == NULL) {
    fprintf(stderr, "hgen: no .hgen directory above %s; using defaults\n",
            target);
  }

  Config cfg;
  if (config_load(root, &cfg) != 0) {
    free(root);
    return EXIT_FAILURE;
  }
  ctx.opts.root = root;
  ctx.opts.config = &cfg;

  if (S_ISDIR(info.st_mode)) {
    int walk_rc = project_walk(target, root, on_file, &ctx);
    if (walk_rc != 0) {
      result = EXIT_FAILURE;
    }
  } else {
    on_file(target, &ctx);
  }

  config_free(&cfg);
  free(root);

  int total = ctx.stats.created + ctx.stats.updated +
              ctx.stats.unchanged + ctx.stats.skipped + ctx.stats.errors;

  fprintf(stderr,
          "%d file%s, %d created(+), %d updated(~), %d unchanged, "
          "%d skipped(-), %d errors(!)\n",
          total, total == 1 ? "" : "s", ctx.stats.created, ctx.stats.updated,
          ctx.stats.unchanged, ctx.stats.skipped, ctx.stats.errors);

  if (ctx.stats.errors > 0)
    result = EXIT_FAILURE;

  return result;
}
