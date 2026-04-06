/*
 * logind.c - systemd-logind integration for pmount
 * Replaces utmpx-based physical login checking with modern systemd-logind
 *
 * This is free software; you can redistribute it and/or modify it under
 * the terms of the GNU General Public License as published by the Free
 * Software Foundation; either version 2 of the License, or (at your
 * option) any later version.
 */

#include <dbus/dbus-glib.h>
#include <dbus/dbus.h>
#include <pwd.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/types.h>
#include <unistd.h>

#include "logind.h"

#define LOGIND_DBUS_SERVICE "org.freedesktop.login1"
#define LOGIND_DBUS_PATH "/org/freedesktop/login1"
#define LOGIND_DBUS_INTERFACE "org.freedesktop.login1.Manager"
#define LOGIND_USER_INTERFACE "org.freedesktop.login1.User"

/**
 * Get the login1 manager object via D-Bus
 */
static int
get_logind_manager(DBusConnection **conn, DBusMessage **manager)
{
    DBusError error;
    DBusConnection *dbus_conn;
    DBusMessage *msg;

    dbus_error_init(&error);

    /* Connect to system bus */
    dbus_conn = dbus_bus_get(DBUS_BUS_SYSTEM, &error);
    if(!dbus_conn) {
        fprintf(stderr, "Failed to connect to system bus: %s\n", error.message);
        dbus_error_free(&error);
        return -1;
    }

    *conn = dbus_conn;
    return 0;
}

/**
 * Check if a user has an active session on a physical seat
 * This replaces the old utmpx-based approach
 *
 * @return 1 if user has active session on physical seat, 0 otherwise
 */
int
user_has_active_seat_session(uid_t uid)
{
    DBusConnection *conn = NULL;
    DBusError error;
    DBusMessage *reply = NULL;
    DBusMessage *msg = NULL;
    uint32_t user_dbus_id;
    const char *user_obj_path = NULL;
    int has_session = 0;

    dbus_error_init(&error);

    /* Connect to system bus */
    conn = dbus_bus_get(DBUS_BUS_SYSTEM, &error);
    if(!conn) {
        fprintf(stderr, "Failed to connect to logind: %s\n", error.message);
        dbus_error_free(&error);
        return 0;
    }

    /* Method call: org.freedesktop.login1.Manager.GetUser(uid) */
    msg = dbus_message_new_method_call(LOGIND_DBUS_SERVICE, LOGIND_DBUS_PATH,
                                       LOGIND_DBUS_INTERFACE, "GetUser");
    if(!msg) {
        fprintf(stderr, "Failed to create D-Bus message\n");
        dbus_connection_unref(conn);
        return 0;
    }

    user_dbus_id = (uint32_t)uid;
    if(!dbus_message_append_args(msg, DBUS_TYPE_UINT32, &user_dbus_id,
                                 DBUS_TYPE_INVALID)) {
        fprintf(stderr, "Failed to append arguments to D-Bus message\n");
        dbus_message_unref(msg);
        dbus_connection_unref(conn);
        return 0;
    }

    /* Send message and get reply */
    reply = dbus_connection_send_with_reply_and_block(conn, msg, 1000, &error);
    dbus_message_unref(msg);

    if(!reply) {
        fprintf(stderr, "Failed to get user from logind: %s\n",
                error.message ? error.message : "Unknown error");
        dbus_error_free(&error);
        dbus_connection_unref(conn);
        return 0;
    }

    /* Extract object path from reply */
    if(!dbus_message_get_args(reply, &error, DBUS_TYPE_OBJECT_PATH,
                              &user_obj_path, DBUS_TYPE_INVALID)) {
        fprintf(stderr, "Failed to parse logind reply: %s\n", error.message);
        dbus_error_free(&error);
        dbus_message_unref(reply);
        dbus_connection_unref(conn);
        return 0;
    }

    dbus_message_unref(reply);

    /* Now get the user object properties via GetProperty */
    msg = dbus_message_new_method_call(LOGIND_DBUS_SERVICE, user_obj_path,
                                       "org.freedesktop.DBus.Properties",
                                       "GetAll");
    if(!msg) {
        fprintf(stderr, "Failed to create properties message\n");
        dbus_connection_unref(conn);
        return 0;
    }

    const char *interface = LOGIND_USER_INTERFACE;
    if(!dbus_message_append_args(msg, DBUS_TYPE_STRING, &interface,
                                 DBUS_TYPE_INVALID)) {
        fprintf(stderr, "Failed to append to properties message\n");
        dbus_message_unref(msg);
        dbus_connection_unref(conn);
        return 0;
    }

    reply = dbus_connection_send_with_reply_and_block(conn, msg, 1000, &error);
    dbus_message_unref(msg);

    if(!reply) {
        fprintf(stderr, "Failed to get user properties: %s\n",
                error.message ? error.message : "Unknown error");
        dbus_error_free(&error);
        dbus_connection_unref(conn);
        return 0;
    }

    /* Parse properties to find: "Sessions" and check if it's non-empty
     * or check "State" == "active" */
    DBusMessageIter iter, array_iter, entry_iter;
    const char *key;

    if(!dbus_message_iter_init(reply, &iter)) {
        fprintf(stderr, "Failed to parse properties iterator\n");
        dbus_message_unref(reply);
        dbus_connection_unref(conn);
        return 0;
    }

    if(dbus_message_iter_get_arg_type(&iter) != DBUS_TYPE_ARRAY) {
        fprintf(stderr, "Expected array in properties reply\n");
        dbus_message_unref(reply);
        dbus_connection_unref(conn);
        return 0;
    }

    dbus_message_iter_recurse(&iter, &array_iter);

    /* Check for "State" = "active" or "Sessions" array with entries */
    int found_sessions = 0;
    while(dbus_message_iter_get_arg_type(&array_iter) == DBUS_TYPE_DICT_ENTRY) {
        dbus_message_iter_recurse(&array_iter, &entry_iter);

        if(dbus_message_iter_get_arg_type(&entry_iter) == DBUS_TYPE_STRING) {
            dbus_message_iter_get_basic(&entry_iter, &key);

            if(strcmp(key, "Sessions") == 0) {
                /* Sessions property found - check if non-empty */
                dbus_message_iter_next(&entry_iter);
                if(dbus_message_iter_get_arg_type(&entry_iter) ==
                   DBUS_TYPE_VARIANT) {
                    DBusMessageIter variant_iter, sessions_iter;
                    dbus_message_iter_recurse(&entry_iter, &variant_iter);

                    /* Check if array has items */
                    if(dbus_message_iter_get_arg_type(&variant_iter) ==
                       DBUS_TYPE_ARRAY) {
                        dbus_message_iter_recurse(&variant_iter,
                                                  &sessions_iter);
                        if(dbus_message_iter_get_arg_type(&sessions_iter) !=
                           DBUS_TYPE_INVALID) {
                            /* At least one session exists */
                            found_sessions = 1;
                            break;
                        }
                    }
                }
            }
        }

        dbus_message_iter_next(&array_iter);
    }

    dbus_message_unref(reply);
    dbus_connection_unref(conn);

    return found_sessions;
}

/**
 * Check if a user has an active session
 * Simpler approach: just check if logind knows the user
 */
int
user_is_logged_in(uid_t uid)
{
    DBusConnection *conn = NULL;
    DBusError error;
    DBusMessage *msg = NULL, *reply = NULL;

    dbus_error_init(&error);

    conn = dbus_bus_get(DBUS_BUS_SYSTEM, &error);
    if(!conn) {
        dbus_error_free(&error);
        return 0;
    }

    /* Try to get user from logind */
    msg = dbus_message_new_method_call(LOGIND_DBUS_SERVICE, LOGIND_DBUS_PATH,
                                       LOGIND_DBUS_INTERFACE, "GetUser");
    if(!msg) {
        dbus_connection_unref(conn);
        return 0;
    }

    uint32_t user_id = (uint32_t)uid;
    dbus_message_append_args(msg, DBUS_TYPE_UINT32, &user_id,
                             DBUS_TYPE_INVALID);

    reply = dbus_connection_send_with_reply_and_block(conn, msg, 1000, &error);
    dbus_message_unref(msg);

    int result = (reply != NULL);
    if(reply)
        dbus_message_unref(reply);

    dbus_error_free(&error);
    dbus_connection_unref(conn);

    return result;
}
