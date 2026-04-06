/*
 * logind.h - systemd-logind integration for pmount
 *
 * This is free software; you can redistribute it and/or modify it under
 * the terms of the GNU General Public License as published by the Free
 * Software Foundation; either version 2 of the License, or (at your
 * option) any later version.
 */

#ifndef PMOUNT_LOGIND_H
#define PMOUNT_LOGIND_H

#include <sys/types.h>

/**
 * Check if a user has an active session on a physical seat
 * This is the modern replacement for utmpx-based physical login checks
 * 
 * @param uid The user ID to check
 * @return 1 if the user has an active session on a physical seat, 0 otherwise
 */
int user_has_active_seat_session(uid_t uid);

/**
 * Check if a user is logged in via systemd-logind
 * 
 * @param uid The user ID to check
 * @return 1 if the user is known to logind, 0 otherwise
 */
int user_is_logged_in(uid_t uid);

#endif /* PMOUNT_LOGIND_H */
