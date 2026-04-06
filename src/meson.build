configure_file(output: 'config.h', configuration: cdata)
version = vcs_tag(input: 'version.c.in', output: 'version.c')

shared = [
  'configuration.c',
  'conffile.c',
  'luks.c',
  'policy.c',
  'utils.c',
  'libmount-wrapper.c',
]

# Modern modules (require D-Bus/polkit)
modern_sources = [
  'logind.c',
]

libpmount = static_library('pmount', shared)

# Build D-Bus daemon if D-Bus is enabled and available
if get_option('dbus') == 'enabled' and dbus.found() and get_option('polkit') == 'enabled' and polkit.found()
  executable('pmouted', 
             ['pmouted.c'] + modern_sources,
             version,
             link_with: libpmount,
             dependencies: [dbus, dbus_glib, polkit, gio, glib, libmount, intl],
             install: true,
             install_dir: get_option('libdir'))

  message('Building D-Bus daemon: pmouted')
endif

# Legacy setuid binaries (for compatibility and direct mount operations)
executable('pmount', ['pmount.c', 'fs.c', 'loop.c'],
           version,
           link_with: libpmount,
           dependencies: [blkid, intl, libmount],
           install: true,
           install_mode: ['rwsr-xr-x', 0, false])

executable('pumount', ['pumount.c'],
           version,
           link_with: libpmount,
           dependencies: [intl, libmount],
           install: true,
           install_mode: ['rwsr-xr-x', 0, false])

