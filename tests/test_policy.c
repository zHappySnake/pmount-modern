#define _GNU_SOURCE

/* This program checks that policy.c is doing what it should.
   These checks include:

   * fstab_has_device, to check mismatches

*/

/*
 * Copyright (c) 2008 Vincent Fourmond <fourmond@debian.org>
 *
 * This software is distributed under the terms and conditions of the
 * GNU General Public License. See file GPL for the full text of the license.
 */

#include "policy.h"
#include "utils.h"
#include <errno.h>
#include <stdbool.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/stat.h>
#include <unistd.h>

static int totalTests = 0;
static int testsFailed = 0;

static bool
check_strings_equal(const char *name, const char *str1, const char *str2)
{
    bool rc;
    ++totalTests;
    rc = (!str1 && !str2) || (str1 && str2 && strcmp(str1, str2) == 0);
    fprintf(stderr, "%s (\"%s\", \"%s\"): %s\n", name, str1 ? str1 : "(null)",
            str2 ? str2 : "(null)", rc ? "success" : "failure");
    if(!rc)
        ++testsFailed;
    return rc;
}

static bool
check_int_equal(const char *name, int expected, int actual)
{
    bool rc;

    ++totalTests;
    rc = expected == actual;
    fprintf(stderr, "%s (%d, %d): %s\n", name, expected, actual,
            rc ? "success" : "failure");
    if(!rc)
        ++testsFailed;
    return rc;
}

int
main(void)
{
    char tmpdir_template[] = "/tmp/pmount-policy-XXXXXX";
    char *created_dir = tmpdir_template;
    char *resolved_device = NULL;
    int tmpfd;

    enable_debug = 1;

    /* First checks: fstab_has_device */

    check_strings_equal(
        "check_fstab, simple", "check_fstab/a",
        fstab_has_device("check_fstab/fstab", "check_fstab/a", NULL, NULL));

    check_strings_equal(
        "check_fstab, argument link", "check_fstab/a",
        fstab_has_device("check_fstab/fstab", "check_fstab/b", NULL, NULL));

    check_strings_equal(
        "check_fstab, fstab link", "check_fstab/e",
        fstab_has_device("check_fstab/fstab", "check_fstab/d", NULL, NULL));

    check_strings_equal(
        "check_fstab, fstab double link", "check_fstab/e",
        fstab_has_device("check_fstab/fstab", "check_fstab/c", NULL, NULL));

    check_int_equal("check_fstab_mntpt without device output", 1,
                    fstab_has_mntpt("check_fstab/fstab", "/foo", NULL));
    check_int_equal("check_fstab_mntpt with device output", 1,
                    fstab_has_mntpt("check_fstab/fstab", "/foo",
                                    &resolved_device));
    check_strings_equal("check_fstab_mntpt returned device", "check_fstab/a",
                        resolved_device);
    free(resolved_device);

    tmpfd = mkstemp(tmpdir_template);
    if(tmpfd < 0) {
        fprintf(stderr, "mkstemp failed: %s\n", strerror(errno));
        return 1;
    }
    close(tmpfd);
    unlink(tmpdir_template);

    if(mkdir(created_dir, 0700) != 0) {
        fprintf(stderr, "mkdir failed: %s\n", strerror(errno));
        return 1;
    }

    check_int_equal("mntpt_valid returns 0 on success", 0,
                    mntpt_valid(created_dir));
    {
        char stamp_path[1024];

        snprintf(stamp_path, sizeof(stamp_path), "%s/.created_by_pmount",
                 created_dir);
        unlink(stamp_path);
    }
    rmdir(created_dir);

    fprintf(stderr, "\n%d tests, %d failed\n", totalTests, testsFailed);
    return testsFailed != 0;
}
