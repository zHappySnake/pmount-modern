/*
 * libmount-wrapper.h - Modern mount operations using libmount
 *
 * This is free software; you can redistribute it and/or modify it under
 * the terms of the GNU General Public License as published by the Free
 * Software Foundation; either version 2 of the License, or (at your
 * option) any later version.
 */

#ifndef PMOUNT_LIBMOUNT_WRAPPER_H
#define PMOUNT_LIBMOUNT_WRAPPER_H

#include <sys/types.h>

/**
 * Mount information structure
 * This holds the details about a mounted filesystem
 */
struct pmount_mount_info {
    char device[256];       /* Device path */
    char mount_point[256];  /* Mount point */
    char fstype[64];        /* Filesystem type */
    char options[512];      /* Mount options */
};

/**
 * Callback function for mount enumeration
 * 
 * @param info Mount information
 * @param userdata User-provided data
 * @return 0 to continue, non-zero to stop enumeration
 */
typedef int (*mount_callback)(const struct pmount_mount_info *info, void *userdata);

/**
 * Check if a device/mount point is already mounted
 * 
 * @param device Device path (e.g., /dev/sda1) or NULL to skip
 * @param mount_point Mount point path or NULL to skip
 * @return 1 if already mounted, 0 if not, -1 on error
 */
int mount_check_mounted(const char *device, const char *mount_point);

/**
 * Get information about a mounted device
 * 
 * @param device Device path
 * @param info Pointer to pmount_mount_info struct to fill
 * @return 0 on success, -1 if not mounted, -2 on error
 */
int mount_get_info(const char *device, struct pmount_mount_info *info);

/**
 * Enumerate all mounted filesystems
 * 
 * @param callback Function to call for each mount
 * @param userdata User data to pass to callback
 * @return Number of mounts enumerated, or -1 on error
 */
int mount_enumerate(mount_callback callback, void *userdata);

/**
 * Find a device's mount point using libmount
 * 
 * @param device Device path
 * @param mount_point Buffer to store the mount point
 * @param size Size of buffer
 * @return 0 on success, -1 if not mounted, -2 on error
 */
int mount_find_mount_point(const char *device, char *mount_point, size_t size);

/**
 * Get libmount version string
 *
 * @return Version string (do not free), or NULL on error
 */
const char *mount_get_libmount_version(void);

#endif /* PMOUNT_LIBMOUNT_WRAPPER_H */
