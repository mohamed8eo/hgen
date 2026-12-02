#define _DEFAULT_SOURCE
#define _POSIX_C_SOURCE 200809L

#include "test.h"
#include "project/config.h"
#include "project/project.h"

#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/stat.h>
#include <unistd.h>

static const char *tmpdir = "build/test_config_root";

static void config_path(char *buf, size_t size) {
  snprintf(buf, size, "%s/%s/%s", tmpdir, HGENDIR, HGENCONFIG);
}

static void setup_dir(void) {
  char hgen_dir[512];

  mkdir(tmpdir, 0755);
  snprintf(hgen_dir, sizeof(hgen_dir), "%s/%s", tmpdir, HGENDIR);
  mkdir(hgen_dir, 0755);

  char path[512];
  config_path(path, sizeof(path));
  remove(path);
}

static void write_config(const char *text) {
  char path[512];
  config_path(path, sizeof(path));

  FILE *fp = fopen(path, "w");
  CHECK(fp != NULL);
  if (fp != NULL) {
    fputs(text, fp);
    fclose(fp);
  }
}

/* ---- config_load tests ---- */

static void test_missing_file_defaults(void) {
  setup_dir();
  Config cfg;
  CHECK_INT(config_load(tmpdir, &cfg), 0);
  CHECK(cfg.header_dir == NULL);

  char path[512];
  config_path(path, sizeof(path));
  CHECK(access(path, F_OK) != 0);

  config_free(&cfg);
}

static void test_null_root_defaults(void) {
  Config cfg;
  CHECK_INT(config_load(NULL, &cfg), 0);
  CHECK(cfg.header_dir == NULL);
  config_free(&cfg);
}

static void test_spaces_around_equals(void) {
  setup_dir();
  write_config("header_dir   =   include   \n");

  Config cfg;
  CHECK_INT(config_load(tmpdir, &cfg), 0);
  CHECK_STR(cfg.header_dir, "include");
  config_free(&cfg);
}

static void test_comments_and_blanks(void) {
  setup_dir();
  write_config("# header_dir = nope\n"
               "   # another comment\n"
               "\n"
               "header_dir = include\n");

  Config cfg;
  CHECK_INT(config_load(tmpdir, &cfg), 0);
  CHECK_STR(cfg.header_dir, "include");
  config_free(&cfg);
}

static void test_crlf_lines(void) {
  setup_dir();
  write_config("header_dir = include\r\n");

  Config cfg;
  CHECK_INT(config_load(tmpdir, &cfg), 0);
  CHECK_STR(cfg.header_dir, "include");
  config_free(&cfg);
}

static void test_unknown_key_ignored(void) {
  setup_dir();
  write_config("unknown = value\n"
               "header_dir = include\n"
               "another_key = another value\n");

  Config cfg;
  CHECK_INT(config_load(tmpdir, &cfg), 0);
  CHECK_STR(cfg.header_dir, "include");
  config_free(&cfg);
}

static void test_unknown_key_only_gives_defaults(void) {
  setup_dir();
  write_config("unknown = value\n");

  Config cfg;
  CHECK_INT(config_load(tmpdir, &cfg), 0);
  CHECK(cfg.header_dir == NULL);
  config_free(&cfg);
}

static void test_absolute_path_rejected(void) {
  setup_dir();
  write_config("header_dir = /usr/include\n");

  Config cfg;
  CHECK_INT(config_load(tmpdir, &cfg), -1);
  CHECK(cfg.header_dir == NULL);
  config_free(&cfg);
}

static void test_dotdot_path_rejected(void) {
  setup_dir();
  write_config("header_dir = include/../headers\n");

  Config cfg;
  CHECK_INT(config_load(tmpdir, &cfg), -1);
  CHECK(cfg.header_dir == NULL);
  config_free(&cfg);
}

static void test_bare_dotdot_rejected(void) {
  setup_dir();
  write_config("header_dir = ..\n");

  Config cfg;
  CHECK_INT(config_load(tmpdir, &cfg), -1);
  CHECK(cfg.header_dir == NULL);
  config_free(&cfg);
}

static void test_nested_relative_path_accepted(void) {
  setup_dir();
  write_config("header_dir = generated/include\n");

  Config cfg;
  CHECK_INT(config_load(tmpdir, &cfg), 0);
  CHECK_STR(cfg.header_dir, "generated/include");
  config_free(&cfg);
}

static void test_free_resets(void) {
  setup_dir();
  write_config("header_dir = include\n");

  Config cfg;
  CHECK_INT(config_load(tmpdir, &cfg), 0);
  CHECK_STR(cfg.header_dir, "include");
  config_free(&cfg);
  CHECK(cfg.header_dir == NULL);
}

int main(void) {
  test_missing_file_defaults();
  test_null_root_defaults();
  test_spaces_around_equals();
  test_comments_and_blanks();
  test_crlf_lines();
  test_unknown_key_ignored();
  test_unknown_key_only_gives_defaults();
  test_absolute_path_rejected();
  test_dotdot_path_rejected();
  test_bare_dotdot_rejected();
  test_nested_relative_path_accepted();
  test_free_resets();

  char path[512];
  config_path(path, sizeof(path));
  remove(path);

  char hgen_dir[512];
  snprintf(hgen_dir, sizeof(hgen_dir), "%s/%s", tmpdir, HGENDIR);
  rmdir(hgen_dir);
  rmdir(tmpdir);

  TEST_REPORT("config");
}
