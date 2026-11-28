/* reg_dump.c — print a registry file the way the device sees it.
 *
 * Verification tool: the C registry is the device's source of truth, so being
 * able to diff its reading of apps.json against the JSON itself is the whole
 * point. Columns: idx id name local web category origin.
 */
#include <stdio.h>

#include "ui/registry/registry.h"

int main(int argc, char **argv)
{
    if (argc < 2) {
        fprintf(stderr, "usage: reg_dump apps.json\n");
        return 2;
    }
    registry *r = registry_load_file(argv[1]);
    if (r == NULL) {
        fprintf(stderr, "registry_load_file failed\n");
        return 1;
    }
    printf("count=%zu\n", registry_count(r));
    for (size_t i = 0; i < registry_count(r); i++) {
        const registry_app *a = registry_get(r, i);
        printf("%zu\t%s\t%s\t%s\t%s\t%s\t%s\n", i, a->id, a->name,
               a->local[0] ? a->local : "-", a->web[0] ? a->web : "-",
               a->category[0] ? a->category : "-", a->origin[0] ? a->origin : "-");
    }
    registry_free(r);
    return 0;
}
