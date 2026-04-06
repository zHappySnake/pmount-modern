# pmount modernized ("policy mount")

Mount removable devices as normal user.

## Build & use

``` shell
#Configure with modern features
meson setup build -Dbus=enabled -Dpolkit=enabled -Dsystemd=enabled
ninja -C build
sudo ninja -C build install

# Start service
sudo systemctl start pmount-dbus

# Use normally
pmount /dev/sda1
pumount /media/disk
```
