project('pmount',
        'c',
        version: '0.10.0-dbus',
        default_options: [
          'c_std=c17',
          'warning_level=2'
        ])

cc = meson.get_compiler('c')
blkid = dependency('blkid', required: false)
bash_comp = dependency('bash-completion', required: false)
intl = cc.find_library('intl', required: false)

# Modern dependencies
dbus = dependency('dbus-1', required: get_option('dbus') == 'enabled')
dbus_glib = dependency('dbus-glib-1', required: get_option('dbus') == 'enabled')
polkit = dependency('polkit-gobject-1', required: get_option('polkit') == 'enabled')
gio = dependency('gio-2.0', required: true)
glib = dependency('glib-2.0', required: true)
libmount = dependency('mount', required: true)
systemd = dependency('systemd', required: get_option('systemd') == 'enabled')

cdata = configuration_data()

cdata.set10('HAVE_BLKID', blkid.found())
if not blkid.found()
  message('Missing blkid library: you will not have fs autodetection.')
endif

prefix = get_option('prefix')
datadir = prefix / get_option('datadir')
sysconfdir = prefix / get_option('sysconfdir')
sharedstatedir = prefix / get_option('sharedstatedir')
dbus_system_services_dir = dbus.get_variable(pkgconfig: 'system_bus_services_dir')
dbus_system_policy_dir = dbus.get_variable(pkgconfig: 'sysconfdir') / 'dbus-1' / 'system.d'

if get_option('bash-completions')
  bash_files = files('completions' / 'bash' / 'pmount')
  if bash_comp.found()
    bash_install_dir = bash_comp.get_pkgconfig_variable(
      'completionsdir', define_variable: ['datadir', datadir])
  else
    bash_install_dir = datadir / 'bash-completion' / 'completions'
  endif
  install_data(bash_files, install_dir: bash_install_dir)
endif

cdata.set10('CRYPTSETUP_RUID', get_option('ruid-root-cryptsetup'))
if get_option('ruid-root-cryptsetup')
  message('Will be running cryptsetup with EUID = RUID = 0.')
endif

if not get_option('media-dir').endswith('/')
  cdata.set_quoted('MEDIADIR', get_option('media-dir') + '/')
else
  cdata.set_quoted('MEDIADIR', get_option('media-dir'))
endif
cdata.set_quoted('LOCKDIR',  sharedstatedir / 'pmount-locks')

cdata.set_quoted('ALLOWLIST', sysconfdir / 'pmount.allow')
cdata.set_quoted('SYSTEM_CONFFILE', sysconfdir / 'pmount.conf')

cdata.set_quoted('MOUNTPROG', get_option('mount-prog'))
cdata.set_quoted('UMOUNTPROG', get_option('umount-prog'))
cdata.set_quoted('CRYPTSETUPPROG', get_option('cryptsetup-prog'))
cdata.set_quoted('MOUNT_NTFS_3G', get_option('mount-ntfs-3g'))
cdata.set_quoted('FSCKPROG', get_option('fsck-prog'))
cdata.set_quoted('LOSETUPPROG', get_option('losetup-prog'))

install_data(
  files('etc' / 'pmount.conf', 'etc' / 'pmount.allow'),
  install_dir: sysconfdir)

pmount1 = configure_file(configuration: cdata,
                         input: 'man' / 'pmount.1.in',
                         output: 'pmount.1')
pumount1 = configure_file(configuration: cdata,
                         input: 'man' / 'pumount.1.in',
                         output: 'pumount.1')
install_man(pmount1, pumount1, 'man' / 'pmount.conf.5')

# Install D-Bus and polkit files
if get_option('dbus') == 'enabled' and dbus.found() and get_option('polkit') == 'enabled' and polkit.found()
  # D-Bus service file
  install_data(
    files('data' / 'org.freedesktop.pmount.service'),
    install_dir: dbus_system_services_dir)

  install_data(
    files('data' / 'org.freedesktop.pmount.conf'),
    install_dir: dbus_system_policy_dir)

  # D-Bus interface introspection
  install_data(
    files('data' / 'org.freedesktop.pmount.xml'),
    install_dir: datadir / 'dbus-1' / 'interfaces')

  # PolicyKit policy
  install_data(
    files('data' / 'org.freedesktop.pmount.policy'),
    install_dir: datadir / 'polkit-1' / 'actions')

  # systemd system service
  if get_option('systemd') == 'enabled' and systemd.found()
    install_data(
      files('data' / 'pmount-dbus.service'),
      install_dir: systemd.get_variable(pkgconfig: 'systemdsystemunitdir'))
  endif

  message('D-Bus and polkit support enabled')
else
  message('D-Bus or polkit not enabled or not found, building legacy setuid tools only')
endif

# subdir('po')
subdir('src')
subdir('tests')
