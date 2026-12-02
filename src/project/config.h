#ifndef CONFIG_H
#define CONFIG_H

/* Project configuration, read from <root>/.hgen/config. */
typedef struct {
  char *header_dir; /* relative to the project root; NULL = next to the .c */
} Config;

/* Load the configuration for root. A NULL root or a missing config file
   gives the defaults (header_dir == NULL). Returns 0 on success, -1 on an
   I/O error or an invalid value. */
int  config_load(const char *root, Config *out);
void config_free(Config *cfg);

#endif // !CONFIG_H
