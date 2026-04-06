/*
 * pmouted.c - pmount D-Bus service daemon
 * Modernized pmount using D-Bus instead of setuid binaries
 *
 * This is free software; you can redistribute it and/or modify it under
 * the terms of the GNU General Public License as published by the Free
 * Software Foundation; either version 2 of the License, or (at your
 * option) any later version.
 *
 * This program is distributed in the hope that it will be useful, but
 * WITHOUT ANY WARRANTY; without even the implied warranty of
 * MERCHANTABILITY or FITNESS FOR A PARTICULAR PURPOSE.  See the GNU
 * General Public License for more details.
 *
 * You should have received a copy of the GNU General Public License along
 * with this program; if not, write to the Free Software Foundation, Inc.,
 * 51 Franklin St, Fifth Floor, Boston, MA  02110-1301  USA
 */

#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>
#include <sys/types.h>
#include <signal.h>
#include <glib.h>
#include <dbus/dbus.h>
#include <dbus/dbus-glib.h>
#include <polkit/polkit.h>

#include "config.h"
#include "version.h"

#define PMOUNT_DBUS_SERVICE "org.freedesktop.pmount"
#define PMOUNT_DBUS_PATH "/org/freedesktop/pmount"
#define PMOUNT_DBUS_INTERFACE "org.freedesktop.pmount.Operations"

struct pmount_dbus_context {
    GMainLoop *loop;
    DBusConnection *connection;
    PolkitAuthority *authority;
};

static struct pmount_dbus_context ctx = {
    .loop = NULL,
    .connection = NULL,
    .authority = NULL,
};

static volatile int keep_running = 1;

/**
 * Signal handler for graceful shutdown
 */
static void signal_handler(int sig)
{
    if (sig == SIGTERM || sig == SIGINT) {
        keep_running = 0;
        if (ctx.loop)
            g_main_loop_quit(ctx.loop);
    }
}

/**
 * Check if caller has authorization for a given action
 */
static int check_authorization(DBusConnection *connection, 
                               DBusMessage *message,
                               const char *action_id)
{
    const char *caller;
    DBusError error;
    PolkitSubject *subject;
    PolkitAuthorizationResult *result;
    int authorized = 0;

    if (!ctx.authority)
        return 0;

    dbus_error_init(&error);
    caller = dbus_message_get_sender(message);

    if (!caller) {
        g_warning("Could not get message sender");
        return 0;
    }

    subject = polkit_system_bus_name_new(caller);
    if (!subject) {
        g_warning("Could not create polkit subject");
        return 0;
    }

    result = polkit_authority_check_authorization_sync(
        ctx.authority,
        subject,
        action_id,
        NULL,
        POLKIT_CHECK_AUTHORIZATION_FLAGS_ALLOW_USER_INTERACTION,
        NULL,
        NULL);

    if (result) {
        authorized = polkit_authorization_result_get_is_authorized(result);
        g_object_unref(result);
    }

    g_object_unref(subject);
    return authorized;
}

/**
 * D-Bus method: Mount
 * Mounts a removable device with optional parameters
 */
static DBusMessage *method_mount(DBusConnection *connection,
                                 DBusMessage *message,
                                 void *user_data)
{
    DBusMessage *reply = NULL;
    DBusError error;
    const char *device;
    const char *mount_point;
    DBusMessageIter iter, array_iter;
    char **options = NULL;
    int num_options = 0;
    char *mount_path = NULL;

    dbus_error_init(&error);

    /* Check authorization */
    if (!check_authorization(connection, message, 
                            "org.freedesktop.pmount.mount")) {
        return dbus_message_new_error(message,
            DBUS_ERROR_ACCESS_DENIED,
            "Not authorized to mount removable media");
    }

    /* Parse arguments: device, mount_point, options dict */
    if (!dbus_message_get_args(message, &error,
        DBUS_TYPE_STRING, &device,
        DBUS_TYPE_STRING, &mount_point,
        DBUS_TYPE_INVALID)) {
        
        reply = dbus_message_new_error(message,
            DBUS_ERROR_INVALID_ARGS,
            "Invalid arguments");
        dbus_error_free(&error);
        return reply;
    }

    g_message("Mount request: device=%s, mount_point=%s", device, mount_point);

    /* TODO: Implement actual mount logic using libmount
     * This will call the underlying mount_device() function
     * from the refactored pmount.c logic
     */
    mount_path = g_strdup(mount_point);

    reply = dbus_message_new_method_return(message);
    if (!dbus_message_append_args(reply,
        DBUS_TYPE_STRING, &mount_path,
        DBUS_TYPE_INVALID)) {
        
        dbus_message_unref(reply);
        reply = dbus_message_new_error(message,
            DBUS_ERROR_NO_MEMORY,
            "Memory allocation failed");
    }

    g_free(mount_path);
    return reply;
}

/**
 * D-Bus method: Unmount
 * Unmounts a mounted device
 */
static DBusMessage *method_unmount(DBusConnection *connection,
                                   DBusMessage *message,
                                   void *user_data)
{
    DBusMessage *reply = NULL;
    DBusError error;
    const char *mount_point;
    dbus_bool_t lazy = FALSE;

    dbus_error_init(&error);

    /* Check authorization */
    if (!check_authorization(connection, message,
                            "org.freedesktop.pmount.unmount")) {
        return dbus_message_new_error(message,
            DBUS_ERROR_ACCESS_DENIED,
            "Not authorized to unmount removable media");
    }

    if (!dbus_message_get_args(message, &error,
        DBUS_TYPE_STRING, &mount_point,
        DBUS_TYPE_BOOLEAN, &lazy,
        DBUS_TYPE_INVALID)) {
        
        reply = dbus_message_new_error(message,
            DBUS_ERROR_INVALID_ARGS,
            "Invalid arguments");
        dbus_error_free(&error);
        return reply;
    }

    g_message("Unmount request: mount_point=%s, lazy=%d", 
             mount_point, lazy);

    /* TODO: Implement actual unmount logic using libmount */

    reply = dbus_message_new_method_return(message);
    return reply;
}

/**
 * D-Bus method: GetMountInfo
 * Returns information about mounted device
 */
static DBusMessage *method_get_mount_info(DBusConnection *connection,
                                         DBusMessage *message,
                                         void *user_data)
{
    DBusMessage *reply = NULL;
    DBusError error;
    const char *device;
    DBusMessageIter iter, array_iter;

    dbus_error_init(&error);

    if (!dbus_message_get_args(message, &error,
        DBUS_TYPE_STRING, &device,
        DBUS_TYPE_INVALID)) {
        
        reply = dbus_message_new_error(message,
            DBUS_ERROR_INVALID_ARGS,
            "Invalid arguments");
        dbus_error_free(&error);
        return reply;
    }

    g_message("Mount info request: device=%s", device);

    reply = dbus_message_new_method_return(message);
    dbus_message_iter_init_append(reply, &iter);
    
    if (!dbus_message_iter_open_container(&iter, DBUS_TYPE_ARRAY,
                                         "{ss}", &array_iter)) {
        dbus_message_unref(reply);
        return dbus_message_new_error(message,
            DBUS_ERROR_NO_MEMORY,
            "Memory allocation failed");
    }

    /* TODO: Add mount info key-value pairs using dbus_message_iter_append_* */

    if (!dbus_message_iter_close_container(&iter, &array_iter)) {
        dbus_message_unref(reply);
        return dbus_message_new_error(message,
            DBUS_ERROR_NO_MEMORY,
            "Memory allocation failed");
    }

    return reply;
}

/**
 * D-Bus method: ListRemovableDevices
 * Returns array of all removable devices
 */
static DBusMessage *method_list_devices(DBusConnection *connection,
                                       DBusMessage *message,
                                       void *user_data)
{
    DBusMessage *reply = NULL;
    DBusMessageIter iter, array_iter;

    g_message("List removable devices request");

    reply = dbus_message_new_method_return(message);
    dbus_message_iter_init_append(reply, &iter);

    if (!dbus_message_iter_open_container(&iter, DBUS_TYPE_ARRAY,
                                         "a{ss}", &array_iter)) {
        dbus_message_unref(reply);
        return dbus_message_new_error(message,
            DBUS_ERROR_NO_MEMORY,
            "Memory allocation failed");
    }

    /* TODO: Enumerate removable devices and add to array */

    if (!dbus_message_iter_close_container(&iter, &array_iter)) {
        dbus_message_unref(reply);
        return dbus_message_new_error(message,
            DBUS_ERROR_NO_MEMORY,
            "Memory allocation failed");
    }

    return reply;
}

/**
 * D-Bus message filter for method dispatch
 */
static DBusHandlerResult message_handler(DBusConnection *connection,
                                        DBusMessage *message,
                                        void *user_data)
{
    DBusMessage *reply = NULL;

    g_debug("D-Bus message: %s.%s on %s",
           dbus_message_get_interface(message),
           dbus_message_get_member(message),
           dbus_message_get_path(message));

    if (dbus_message_is_method_call(message, PMOUNT_DBUS_INTERFACE, "Mount")) {
        reply = method_mount(connection, message, user_data);
    }
    else if (dbus_message_is_method_call(message, PMOUNT_DBUS_INTERFACE, "Unmount")) {
        reply = method_unmount(connection, message, user_data);
    }
    else if (dbus_message_is_method_call(message, PMOUNT_DBUS_INTERFACE, "GetMountInfo")) {
        reply = method_get_mount_info(connection, message, user_data);
    }
    else if (dbus_message_is_method_call(message, PMOUNT_DBUS_INTERFACE, "ListRemovableDevices")) {
        reply = method_list_devices(connection, message, user_data);
    }
    else if (dbus_message_is_method_call(message, 
                                         "org.freedesktop.DBus.Introspectable",
                                         "Introspect")) {
        /* TODO: Load introspection XML from file */
        const char *xml = 
            "<!DOCTYPE node PUBLIC \"-//freedesktop//DTD D-BUS Object Introspection 1.0//EN\"\n"
            " \"http://www.freedesktop.org/standards/dbus/1.0/introspect.dtd\">\n"
            "<node>\n"
            "  <interface name=\"org.freedesktop.pmount.Operations\">\n"
            "    <method name=\"Mount\">\n"
            "      <arg type=\"s\" name=\"device\" direction=\"in\"/>\n"
            "      <arg type=\"s\" name=\"mount_point\" direction=\"in\"/>\n"
            "      <arg type=\"s\" name=\"mount_path\" direction=\"out\"/>\n"
            "    </method>\n"
            "  </interface>\n"
            "</node>\n";

        reply = dbus_message_new_method_return(message);
        dbus_message_append_args(reply,
                                DBUS_TYPE_STRING, &xml,
                                DBUS_TYPE_INVALID);
    }
    else {
        reply = dbus_message_new_error(message,
            DBUS_ERROR_UNKNOWN_METHOD,
            "Method not found");
    }

    if (reply) {
        dbus_connection_send(connection, reply, NULL);
        dbus_message_unref(reply);
        return DBUS_HANDLER_RESULT_HANDLED;
    }

    return DBUS_HANDLER_RESULT_NOT_YET_HANDLED;
}

/**
 * Initialize D-Bus connection and register service
 */
static int dbus_init(void)
{
    DBusError error;
    int ret;

    dbus_error_init(&error);

    ctx.connection = dbus_bus_get(DBUS_BUS_SYSTEM, &error);
    if (!ctx.connection) {
        g_critical("Failed to connect to system bus: %s", error.message);
        dbus_error_free(&error);
        return -1;
    }

    ret = dbus_bus_request_name(ctx.connection, PMOUNT_DBUS_SERVICE,
                               DBUS_NAME_FLAG_REPLACE_EXISTING,
                               &error);
    if (ret != DBUS_REQUEST_NAME_REPLY_PRIMARY_OWNER) {
        g_critical("Failed to request D-Bus name: %s", error.message);
        dbus_error_free(&error);
        return -1;
    }

    if (!dbus_connection_add_filter(ctx.connection, message_handler, NULL, NULL)) {
        g_critical("Failed to add message filter");
        return -1;
    }

    dbus_bus_add_match(ctx.connection,
                      "type='method_call',interface='" PMOUNT_DBUS_INTERFACE "'",
                      &error);

    g_info("D-Bus service registered as %s", PMOUNT_DBUS_SERVICE);
    return 0;
}

/**
 * Initialize PolicyKit
 */
static int polkit_init(void)
{
    GError *error = NULL;

    ctx.authority = polkit_authority_get_sync(NULL, &error);
    if (!ctx.authority) {
        g_warning("Failed to initialize PolicyKit: %s", 
                 error ? error->message : "Unknown error");
        if (error)
            g_error_free(error);
        return -1;
    }

    g_info("PolicyKit initialized");
    return 0;
}

/**
 * Main program
 */
int main(int argc, char *argv[])
{
    int ret = 0;

    /* Initialize GLib and logging */
    g_setenv("G_MESSAGES_DEBUG", "all", FALSE);
    g_log_set_default_handler((GLogFunc)g_log_default_handler, NULL);

    g_info("pmount D-Bus service starting (version %s)", VERSION);

    /* Register signal handlers */
    signal(SIGTERM, signal_handler);
    signal(SIGINT, signal_handler);

    /* Initialize main loop */
    ctx.loop = g_main_loop_new(NULL, FALSE);
    if (!ctx.loop) {
        g_critical("Failed to create main loop");
        return 1;
    }

    /* Initialize D-Bus */
    if (dbus_init() != 0) {
        g_critical("Failed to initialize D-Bus");
        ret = 1;
        goto out;
    }

    /* Initialize PolicyKit */
    if (polkit_init() != 0) {
        g_warning("PolicyKit not available, running without authorization checks");
    }

    /* Run main loop */
    g_info("Entering main loop");
    g_main_loop_run(ctx.loop);
    g_info("Exiting main loop");

out:
    if (ctx.connection) {
        dbus_connection_unref(ctx.connection);
    }
    if (ctx.authority) {
        g_object_unref(ctx.authority);
    }
    if (ctx.loop) {
        g_main_loop_unref(ctx.loop);
    }

    g_info("pmount D-Bus service stopped");
    return ret;
}
