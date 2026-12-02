#ifndef CMD_SYNC_H
#define CMD_SYNC_H

#include "../sync/sync.h"

typedef struct {
  int created, updated, unchanged, skipped, errors;
} Stats;

/* on_file receives this through project_walk's void *ctx. */
typedef struct {
  Stats stats;
  SyncOptions opts;
} SyncCtx;

void on_file(const char *path, void *ctx);
int cmd_sync(const char *target, int verbose, int dry_run);

#endif // !CMD_SYNC_H
