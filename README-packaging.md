# EasyPrint（易印）打包说明

本项目可打包为麒麟 Linux 的 `.deb` 安装包。

## 编译 Release

```bash
cd /home/liuhao/mycode/helloworld/build-easyprint-unknown-Release
qmake ../easyprint/easyprint.pro
make -j"$(nproc)"
```

注：`.pro` 已内置 `QMAKE_RPATHDIR += $ORIGIN/lib`，二进制自带 RPATH；`lib/`、`plugins/`、`qt.conf` 等由 linuxdeployqt 生成（如需刷新再运行一次，本机环境下该工具可能卡住，使用已有产物即可）。

## 构建 deb 包

```bash
cd /home/liuhao/mycode/helloworld
./packaging/build-deb.sh
```

生成：`dist/easyprint_1.0.0_amd64.deb`，并自动复制到共享文件夹 `/mnt/hgfs/`。

## 麒麟安装

```bash
sudo dpkg -i dist/easyprint_1.0.0_amd64.deb
sudo apt-get -f install
```

安装内容：
- `/opt/easyprint/` 主程序 + Qt 运行库
- `/usr/share/applications/easyprint.desktop` 应用菜单项（易印）
- 各用户桌面快捷方式（postinst 自动生成，postrm 自动清除）
- `/etc/udev/rules.d/99-easyprint-printers.rules` USB 打印机普通用户访问权限

卸载：`sudo dpkg -r easyprint`
