# S1 LCD 驱动实机测试

目标为 OpenWrt 24.10.8 x86_64。此阶段仅验证屏幕，天气为指定样例，不访问网络 API，不写入 UCI，不添加自启动服务。

## 1. 准备和回退

- 在 PVE 记录原 Debian 虚拟机、USB 设备映射及原屏幕服务的名称和启用状态。先停用原屏幕服务，再只将 04d9:fd01 所在的 USB 设备改为直通 OpenWrt。按设备直通会迁移该设备的全部接口，新程序仅申请 HID 接口 1。不要改动其他 USB 设备或路由网络配置。
- 在 OpenWrt 核对 `ubus call system board`，确认版本与架构。在 /sys/bus/usb/devices 下核对设备。若已安装 usbutils，也可使用 `lsusb -d 04d9:fd01`。
- 登录 GitHub，进入 [Actions](https://github.com/chen9751/luci-app-s1panel/actions/workflows/ui.yml)，从成功运行的 Artifacts 下载 s1panel-test-24.10.8-x86_64。解压后把 s1panel-test 和 SHA256SUMS 传到 OpenWrt 的 /tmp/s1test/。目录不存在时先创建。
- 若缺少 libusb-1.0.so.0，先用 `opkg list-installed | grep libusb` 检查，再按需执行 `opkg update && opkg install libusb-1.0-0`。程序使用动态链接。
- 退出测试用 Ctrl+C，程序释放接口，屏幕可能短暂保留上次画面。需要黑屏时先运行 black。回退时停止程序，按原记录恢复 PVE 直通和 Debian 屏幕服务。

## 2. 执行

```sh
cd /tmp/s1test
sha256sum -c SHA256SUMS && chmod +x s1panel-test
./s1panel-test corners
```

核对左上红、右上绿、左下蓝、右下白，每个色块 36 × 36。每次按 Ctrl+C 结束当前测试，再执行下一条。

| 命令 | 预期 |
| --- | --- |
| `./s1panel-test red` | 全红 |
| `./s1panel-test green` | 全绿 |
| `./s1panel-test blue` | 全蓝 |
| `./s1panel-test weather 0 1 26` | 晴天，26° |
| `./s1panel-test weather 0 0 -5` | 晴夜，−5° |
| `./s1panel-test weather 63 1 8` | 降雨，8° |
| `./s1panel-test black` | 全黑 |

weather 参数依次为天气代码、白天 1 或夜晚 0、整数摄氏度。以 [单屏 PNG](../openwrt/tests/preview) 对照，不用截图代替实机核验。

- [ ] 三原色准确，角标位置正确，无裁切、镜像和错行。
- [ ] 记录日志中的传输模式和端点。静态画面保持 30 分钟，观察黑屏、闪烁和意外重绘。
- [ ] 在可回退条件下临时撤下 LCD 直通再恢复，确认重新初始化并恢复画面。不要拔路由器网卡。
- [ ] Ctrl+C 后能重新启动，原 Debian 服务也能恢复。

## 3. 协议与排错

沿用 [原驱动](../drivers/legacy/lcd_device.js) 的竖屏命令和时间心跳。逻辑 (x,y) 映射到硬件 (y,169−x)，RGB565 像素高字节先发。未编号报告省略 node-hid 的前导 0。优先用中断 OUT，无该端点时使用 HID SET_REPORT。每个报告 4104 字节，数据为 26 × 4096 + 2304 字节。保留原协议偏移回绕和最后一包的填充。短写按错误处理。

每次成功写屏后空闲 1.6 秒发送心跳。失败时关闭会话，按 1、2、4、8、16 秒退避，恢复后重新发送方向和整帧。看到 NO_DEVICE 检查直通，NOT_FOUND 检查接口，BUSY 检查其他进程，ACCESS 检查设备权限。遇到 TIMEOUT 或 PIPE 先记录端点及日志，停止程序并恢复原服务。

## 4. 构建

在 Linux x86_64 开发机的 openwrt 目录运行 `python assets/build.py` 和 `sh tests/cross.sh`。需要 Pillow 10.4.0、gcc、make、curl、tar、zstd、bzip2 和 binutils。后者下载固定校验值的 OpenWrt 工具链和 libusb 1.0.27 源码，生成 build/s1panel-test 与 SHA256SUMS。完整自动测试见 [工作流](../.github/workflows/ui.yml)。
