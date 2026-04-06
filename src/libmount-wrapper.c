/*
 * libmount-wrapper.c - Modern mount operations using libmount
 * Replaces manual /proc/mounts and /etc/mtab parsing
 *
 * This is free software; you can redistribute it and/or modify it under
 * the terms of the GNU General Public License as published by the Free
 * Software Foundation; either version 2 of the License, or (at your
 * option) any later version.
 */

#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>
#include <errno.h>

#include <libmount/libmount.h>

#include "libmount-wrapper.h"

/**
 * Check if a device/mount point is already mounted
 *
 * @param device Device path (e.g., /dev/sda1) or NULL to skip
 * @param mount_point Mount point path or NULL to skip
 * @return 1 if already mounted, 0 if not, -1 on error
 */
int mount_check_mounted(const char *device, const char *mount_point)
{
    struct libmnt_table *tb;
    struct libmnt_fs *fs;
    int result = -1;

    tb = mnt_new_table();
    if (!tb) {
        fprintf(stderr, "Error: Failed to create mount table\n");
        return -1;
    }

    /* Parse /proc/mounts (preferred over /etc/mtab for reliability) */
    if (mnt_table_parse_file(tb, "/proc/mounts") < 0) {
        fprintf(stderr, "Error: Failed to parse mount table\n");
        mnt_free_table(tb);
        return -1;
    }

    /* Search by device */
    if (device) {
        fs = mnt_table_find_source(tb, device, MNT_ITER_FORWARD);
        if (fs) {
            result = 1; /* Found - already mounted */
            goto out;
        }
    }

    /* Search by mount point */
    if (mount_point) {
        fs = mnt_table_find_target(tb, mount_point, MNT_ITER_FORWARD);
        if (fs) {
            result = 1; /* Found - already mounted */
            goto out;
        }
    }

    result = 0; /* Not found - not mounted */

out:
    mnt_free_table(tb);
    return result;
}

/**
 * Get information about a mounted device
 *
 * @param device Device path
 * @param info Pointer to pmount_mount_info struct to fill
 * @return 0 on success, -1 if not mounted, -2 on error
 */
int mount_get_info(const char *device, struct pmount_mount_info *info)
{
    struct libmnt_table *tb;
    struct libmnt_fs *fs;
    int result = -1;

    if (!device || !info) {
        fprintf(stderr, "Error: Invalid arguments\n");
        return -2;
    }

    tb = mnt_new_table();
    if (!tb) {
        fprintf(stderr, "Error: Failed to create mount table\n");
        return -2;
    }

    if (mnt_table_parse_file(tb, "/proc/mounts") < 0) {
        fprintf(stderr, "Error: Failed to parse mount table\n");
        mnt_free_table(tb);
        return -2;
    }

    fs = mnt_table_find_source(tb, device, MNT_ITER_FORWARD);
    if (!fs) {
        result = -1; /* Not mounted */
        goto out;
    }

    memset(info, 0, sizeof(*info));

    /* Copy device */
    const char *src = mnt_fs_get_source(fs);
    if (src)
        snprintf(info->device, sizeof(info->device), "%s", src);

    /* Copy mount point */
    const char *target = mnt_fs_get_target(fs);
    if (target)
        snprintf(info->mount_point, sizeof(info->mount_point), "%s", target);

    /* Copy filesystem type */
    const char *fstype = mnt_fs_get_fstype(fs);
    if (fstype)
        snprintf(info->fstype, sizeof(info->fstype), "%s", fstype);

    /* Copy mount options */
    const char *options = mnt_fs_get_options(fs);
    if (options)
        snprintf(info->options, sizeof(info->options), "%s", options);

    result = 0; /* Success */

out:
    mnt_free_table(tb);
    return result;
}

/**
 * Enumerate all mounted filesystems
 *
 * @param callback Function to call for each mount
 * @param userdata User data to pass to callback
 * @return Number of mounts enumerated, or -1 on error
 */
int mount_enumerate(mount_callback callback, void *userdata)
{
    struct libmnt_table *tb;
    struct libmnt_iter *iter;
    struct libmnt_fs *fs;
    int count = 0;
    int rc = -1;

    if (!callback) {
        fprintf(stderr, "Error: Invalid callback\n");
        return -1;
    }

    tb = mnt_new_table();
    if (!tb) {
        fprintf(stderr, "Error: Failed to create mount table\n");
        return -1;
    }

    iter = mnt_new_iter(MNT_ITER_FORWARD);
    if (!iter) {
        fprintf(stderr, "Error: Failed to create iterator\n");
        mnt_free_table(tb);
        return -1;
    }

    if (mnt_table_parse_file(tb, "/proc/mounts") < 0) {
        fprintf(stderr, "Error: Failed to parse mount table\n");
        rc = -1;
        goto out;
    }

    while (mnt_table_next_fs(tb, iter, &fs) == 0) {
        struct pmount_mount_info info;
        memset(&info, 0, sizeof(info));

        const char *src = mnt_fs_get_source(fs);
        if (src)
            snprintf(info.device, sizeof(info.device), "%s", src);

        const char *target = mnt_fs_get_target(fs);
        if (target)
            snprintf(info.mount_point, sizeof(info.mount_point), "%s", target);

        const char *fstype = mnt_fs_get_fstype(fs);
        if (fstype)
            snprintf(info.fstype, sizeof(info.fstype), "%s", fstype);

        const char *options = mnt_fs_get_options(fs);
        if (options)
            snprintf(info.options, sizeof(info.options), "%s", options);

        if (callback(&info, userdata) != 0)
            break;

        count++;
    }

    rc = count;

out:
    mnt_free_iter(iter);
    mnt_free_table(tb);
    return rc;
}

/**
 * Find a device's mount point using libmount
 *
 * @param device Device path
 * @param mount_point Buffer to store the mount point
 * @param size Size of buffer
 * @return 0 on success, -1 if not mounted, -2 on error
 */
int mount_find_mount_point(const char *device, char *mount_point, size_t size)
{
    struct libmnt_table *tb;
    struct libmnt_fs *fs;
    int result = -1;

    if (!device || !mount_point) {
        fprintf(stderr, "Error: Invalid arguments\n");
        return -2;
    }

    tb = mnt_new_table();
    if (!tb) {
        fprintf(stderr, "Error: Failed to create mount table\n");
        return -2;
    }

    if (mnt_table_parse_file(tb, "/proc/mounts") < 0) {
        fprintf(stderr, "Error: Failed to parse mount table\n");
        mnt_free_table(tb);
        return -2;
    }

    fs = mnt_table_find_source(tb, device, MNT_ITER_FORWARD);
    if (!fs) {
        result = -1; /* Not mounted */
        goto out;
    }

    const char *target = mnt_fs_get_target(fs);
    if (target) {
        snprintf(mount_point, size, "%s", target);
        result = 0; /* Success */
    } else {
        result = -2; /* Error getting mount point */
    }

out:
    mnt_free_table(tb);
    return result;
}

/**
 * Get libmount version string
 *
 * @return Version string (do not free), or NULL on error
 */
const char *mount_get_libmount_version(void)
{
    const char *version = NULL;
    int ret = mnt_get_library_version(&version);
    if (ret == 0 && version) {
        return version;
    }
    return NULL;
}
