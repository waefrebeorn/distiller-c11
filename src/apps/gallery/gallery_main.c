/* gallery_main.c — the C11 image viewer the daemon launches in place of
 * app_gallery.py.
 *
 * Behaviour follows v1 so the device feels the same: a flat folder of images,
 * UP/DOWN to browse, SELECT on the last row ("back") to leave.
 *
 * This file is only the decision: parse, scan, then either list or hand over to
 * gallery_session(). Panel and button code lives there, arguments in
 * gallery_options.c, decode in gallery_view.c.
 *
 * Exit code 0 on a normal leave, 2 on a panel error, 1 on setup errors.
 */

#include <stdio.h>

#include "apps/gallery/gallery_options.h"
#include "apps/gallery/gallery_scan.h"
#include "apps/gallery/gallery_session.h"

int main(int argc, char **argv)
{
    gallery_opts opts;
    if (gallery_opts_parse(&opts, argc, argv) != 0) {
        gallery_opts_usage();
        return 1;
    }

    gallery_list list;
    if (gallery_scan(opts.dir, &list) != 0) {
        fprintf(stderr, "gallery: cannot read %s\n", opts.dir);
        return 1;
    }
    if (opts.list_only) {
        printf("%zu image(s) in %s\n", list.count, opts.dir);
        for (size_t i = 0; i < list.count; i++) {
            printf("  %zu %s\n", i, gallery_basename(list.paths[i]));
        }
        return 0;
    }
    if (list.count == 0) {
        fprintf(stderr, "gallery: no .png in %s\n", opts.dir);
        return 1;
    }
    return gallery_session(&list, &opts);
}
