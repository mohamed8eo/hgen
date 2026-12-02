#ifndef SYNC_H
#define SYNC_H

#include "project/config.h"

typedef enum {
  SYNC_ERROR,
  SYNC_UNCHANGED,
  SYNC_CREATED,
  SYNC_UPDATED,
  SYNC_SKIPPED /* nothing to export (e.g. main.c) */
} SyncResult;

typedef struct {
  int verbose;          /* dump the generated header to stdout */
  int dry_run;          /* preview writes, change nothing */
  const char *root;     /* project root, or NULL outside a project */
  const Config *config; /* project configuration, or NULL for defaults */
} SyncOptions;

/* opt may be NULL, which means defaults (quiet, not dry-run). */
SyncResult sync_file(const char *c_path, const SyncOptions *opt);

#endif // !SYNC_H
