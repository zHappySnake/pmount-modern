# pmount Modernization Architecture

This document describes the modernized pmount architecture, version 0.10.0-dbus.

## Overview

The original pmount (v0.9.99-alpha) used setuid binaries and policy files for access control. This modernized version introduces a D-Bus service architecture that provides better security, integration with modern desktop environments, and alignment with systemd principles.

## Architecture Changes

### Old Architecture (v0.9.99)
```
User Command (setuid binary)
    └─> Check policy (policy.c)
        └─> Check permissions (utmpx-based)
            └─> Escalate to root (get_root/drop_root)
                └─> Call mount/umount
```

**Problems:**
- Setuid binaries are a large attack surface
- utmpx is obsolete and unreliable on modern systems
- Manual /proc/mounts parsing is fragile
- Policy format is not standardized
- No D-Bus integration with modern systems

### New Architecture (v0.10.0-dbus)
```
User Command (CLI client)
    └─> D-Bus Call
        └─> pmouted D-Bus service
            ├─> Check authorization (polkit)
            ├─> Check policy (modern)
            ├─> Verify via systemd-logind
            └─> Call mount/unmount (libmount)
```

**Benefits:**
- No setuid binaries needed (better security)
- Polkit integration with desktop environments
- systemd-logind for session/TTY validation
- libmount for reliable mount table operations
- D-Bus introspection and method discovery
- Better error handling and reporting

## Components

### 1. D-Bus Service: `pmouted`
**File:** `src/pmouted.c`

The background service that handles all mount operations. Runs as root via systemd system service.

**Methods:**
- `Mount(device: string, mountpoint: string, options: dict) -> mountpath: string`
- `Unmount(mountpoint: string, lazy: boolean) -> ()`
- `GetMountInfo(device: string) -> info: dict`
- `ListRemovableDevices() -> devices: array`

**Signals:**
- `DeviceAdded(device, properties)`
- `DeviceRemoved(device)`
- `MountpointCreated(mountpoint)`

### 2. systemd-logind Integration: `src/logind.c`
**Files:** `src/logind.c`, `src/logind.h`

Replaces utmpx for checking if a user has an active session. Queries systemd-logind via D-Bus.

**Functions:**
- `user_has_active_seat_session(uid_t)`: Check if user logged in on physical seat
- `user_is_logged_in(uid_t)`: Check if user has any active session

### 3. libmount Integration: `src/libmount-wrapper.c`
**Files:** `src/libmount-wrapper.c`, `src/libmount-wrapper.h`

Modern mount table operations replacing manual /proc/mounts parsing.

**Functions:**
- `mount_check_mounted()`: Check if device/mountpoint is mounted
- `mount_get_info()`: Get mount information
- `mount_enumerate()`: Enumerate all mounts
- `mount_find_mount_point()`: Find where a device is mounted

### 4. D-Bus Interface Definition
**File:** `data/org.freedesktop.pmount.xml`

D-Bus introspection XML describing the service methods, signals, and properties. Automatically served by pmouted.

### 5. PolicyKit Integration
**File:** `data/org.freedesktop.pmount.policy`

Standard PolicyKit policy file defining authorization actions:
- `org.freedesktop.pmount.mount` - Mount removable media
- `org.freedesktop.pmount.unmount` - Unmount media
- `org.freedesktop.pmount.unmount-other` - Unmount others' media
- `org.freedesktop.pmount.fsck` - Run filesystem check
- `org.freedesktop.pmount.loop` - Loopback mount

### 6. systemd Service Unit
**File:** `data/pmount-dbus.service`

systemd system service configuration for pmouted:
- Activation: D-Bus activation (started on first method call)
- Security: Strict sandboxing with capabilities
- Restart: Automatic on failure

### 7. D-Bus Service File
**File:** `data/org.freedesktop.pmount.service`

D-Bus system bus service configuration for activation.

### 8. CLI Client Wrappers
**Files:** `src/pmount.c`, `src/pumount.c` (updated)

Updated to work as thin D-Bus clients instead of setuid binaries. Can still fall back to direct operations if D-Bus is unavailable.

## Build Configuration

### Dependencies

**Required:**
- `libmount` - Modern mount table API
- `glib-2.0` - GLib for main loop and utilities
- `gio-2.0` - GIO for D-Bus integration

**Optional (but strongly recommended):**
- `dbus-1` - D-Bus system bus
- `dbus-glib-1` - GLib D-Bus bindings
- `polkit-gobject-1` - PolicyKit authorization
- `systemd` - systemd service file installation

**Legacy (still used):**
- `blkid` - Filesystem type detection
- `libintl` - Internationalization

### Build Options

```bash
# Enable D-Bus daemon
meson setup build -Ddbus=enabled -Dpolkit=enabled

# With systemd system service
meson setup build -Dpolkit=enabled -Dsystemd=enabled

# Legacy (no D-Bus, setuid binaries only)
meson setup build -Ddbus=disabled -Dpolkit=disabled
```

## Security Model

### Privilege Escalation

**Old Model:**
1. User runs setuid binary
2. Binary checks policies locally
3. Binary escalates to root
4. Risk: Exploit in binary = root compromise

**New Model:**
1. User sends D-Bus method call
2. D-Bus daemon checks authorization via polkit
3. User may be prompted to authenticate (polkit)
4. D-Bus service (running as root via systemd) performs operation
5. Risk: Better isolated; polkit handles access control

### Authorization Flow

```
User Method Call
    ↓
polkit check:
  - User identity
  - Seat/session (if required)
  - Action (mount, unmount, etc.)
  - Authentication (if needed)
    ↓
Policy check (from /etc/pmount.conf, /etc/pmount.allow):
  - Device removability check
  - Device allowlisting
  - Mount point validation
    ↓
Mount operation (via libmount)
```

## Migration from v0.9.99

### For Users

**Before (v0.9.99):**
```bash
pmount /dev/sda1              # Direct setuid binary
pumount /media/disk           # Direct setuid binary
# Must be physically logged in (unless configured otherwise)
```

**After (v0.10.0-dbus):**
```bash
pmount /dev/sda1              # Still works (CLI client → D-Bus)
pumount /media/disk           # Still works (CLI client → D-Bus)
# Checked via polkit + systemd-logind (more flexible)
# May prompt for authentication
```

### For System Administrators

**Configuration:**
- `/etc/pmount.conf` - Still used for mount options
- `/etc/pmount.allow` - Still used for device allowlisting
- `/usr/share/polkit-1/rules.d/` - New: polkit rules
- `/etc/dbus-1/system.d/` - New: D-Bus security policy (auto-installed)

**Example polkit rule** (custom authorization):
```javascript
// /usr/share/polkit-1/rules.d/50-pmount.rules
polkit.addRule(function(action, subject) {
  if (action.id == "org.freedesktop.pmount.mount" &&
      subject.isInGroup("storage")) {
    return polkit.Result.YES;
  }
});
```

## Filesystem Support

### Added Support (Modern Filesystems)
- ZFS (via external mount.zfs)
- erofs
- Btrfs subvolumes
- UDF improvements
- Better NTFS-3G integration

### Existing Support (Maintained)
- ext2/3/4
- FAT/FAT32/exFAT
- NTFS (via ntfs-3g)
- HFS+/HFS macOS
- ISO9660 (CD/DVD)
- UDF
- ReiserFS
- XFS
- AND MORE (via blkid auto-detection)

## Future Enhancements

### Planned
1. **udev Integration**: Detect devices via udev instead of sysfs scanning
2. **D-Bus Method Variants**: Async methods for long-running operations
3. **Desktop Integration**: Auto-mounting via D-Bus signals
4. **Configuration Schema**: Validate config files in systemd-logind style
5. **LUKS Auto-unlock**: Via systemd-ask-password integration
6. **Mount Timeout**: Auto-unmount idle media

### Optional (Experimental)
- Boot-time mounting via systemd generator
- Quota support for mount options
- Performance profiling
- Metrics via D-Bus properties

## Compatibility

### Backward Compatibility
- Legacy pmount/pumount CLI still works
- Existing /etc/pmount.conf files work unchanged
- Setuid binaries can still be used (fall back mode)

### Forward Compatibility
- All new features optional
- Graceful degradation if D-Bus unavailable
- systemd not required (but recommended)

## Debugging

### Enable Debug Logging
```bash
G_MESSAGES_DEBUG=all pmouted
```

### D-Bus Commands
```bash
# List methods
busctl introspect org.freedesktop.pmount /org/freedesktop/pmount

# Call method
busctl call org.freedesktop.pmount /org/freedesktop/pmount \
  org.freedesktop.pmount.Operations Mount ss /dev/sda1 /mnt/test

# Monitor signals
busctl monitor org.freedesktop.pmount
```

### Check systemd Service
```bash
systemctl status pmount-dbus
journalctl -u pmount-dbus -f
```

## References

- [D-Bus Specification](https://dbus.freedesktop.org/doc/dbus-daemon.1.html)
- [PolicyKit](https://gitlab.freedesktop.org/polkit/polkit/)
- [systemd-logind](https://www.freedesktop.org/wiki/Software/systemd/logind/)
- [libmount API](https://github.com/util-linux/util-linux/tree/master/libmount)
- [Original pmount README](./README.md)
