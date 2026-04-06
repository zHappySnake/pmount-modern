/*
 * dbus-interface.h - D-Bus interface definitions for pmount
 *
 * This is free software; you can redistribute it and/or modify it under
 * the terms of the GNU General Public License as published by the Free
 * Software Foundation; either version 2 of the License, or (at your
 * option) any later version.
 */

#ifndef PMOUNT_DBUS_INTERFACE_H
#define PMOUNT_DBUS_INTERFACE_H

#include <dbus/dbus.h>

#define PMOUNT_DBUS_SERVICE "org.freedesktop.pmount"
#define PMOUNT_DBUS_PATH "/org/freedesktop/pmount"
#define PMOUNT_DBUS_INTERFACE "org.freedesktop.pmount.Operations"

/* Method names */
#define PMOUNT_METHOD_MOUNT "Mount"
#define PMOUNT_METHOD_UNMOUNT "Unmount"
#define PMOUNT_METHOD_GET_MOUNT_INFO "GetMountInfo"
#define PMOUNT_METHOD_LIST_DEVICES "ListRemovableDevices"

/* Signal names */
#define PMOUNT_SIGNAL_DEVICE_ADDED "DeviceAdded"
#define PMOUNT_SIGNAL_DEVICE_REMOVED "DeviceRemoved"
#define PMOUNT_SIGNAL_MOUNTPOINT_CREATED "MountpointCreated"

/* Property names */
#define PMOUNT_PROP_LIBMOUNT_VERSION "LibmountVersion"
#define PMOUNT_PROP_PMOUNT_VERSION "PmountVersion"

/* Error names */
#define PMOUNT_ERROR_NOT_AUTHORIZED "org.freedesktop.pmount.Error.NotAuthorized"
#define PMOUNT_ERROR_DEVICE_NOT_FOUND "org.freedesktop.pmount.Error.DeviceNotFound"
#define PMOUNT_ERROR_NOT_REMOVABLE "org.freedesktop.pmount.Error.NotRemovable"
#define PMOUNT_ERROR_ALREADY_MOUNTED "org.freedesktop.pmount.Error.AlreadyMounted"
#define PMOUNT_ERROR_MOUNT_FAILED "org.freedesktop.pmount.Error.MountFailed"
#define PMOUNT_ERROR_UNMOUNT_FAILED "org.freedesktop.pmount.Error.UnmountFailed"
#define PMOUNT_ERROR_PERMISSION_DENIED "org.freedesktop.pmount.Error.PermissionDenied"

/* PolicyKit action IDs */
#define POLKIT_ACTION_MOUNT "org.freedesktop.pmount.mount"
#define POLKIT_ACTION_UNMOUNT "org.freedesktop.pmount.unmount"
#define POLKIT_ACTION_UNMOUNT_OTHER "org.freedesktop.pmount.unmount-other"
#define POLKIT_ACTION_FSCK "org.freedesktop.pmount.fsck"
#define POLKIT_ACTION_LOOP "org.freedesktop.pmount.loop"

/* Client helper functions */
DBusMessage *pmount_call_mount(DBusConnection *conn,
                               const char *device,
                               const char *mount_point,
                               const char **options);

DBusMessage *pmount_call_unmount(DBusConnection *conn,
                                 const char *mount_point,
                                 int lazy);

DBusMessage *pmount_call_get_mount_info(DBusConnection *conn,
                                       const char *device);

DBusMessage *pmount_call_list_devices(DBusConnection *conn);

#endif /* PMOUNT_DBUS_INTERFACE_H */
