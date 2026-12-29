# 在 ACEMAGIC S1 上安装天气屏

适用环境为 OpenWrt 24.10.8 x86_64、opkg、LuCI 和 S1 内置 170 × 320 屏幕。先用 `ubus call system board` 和 `opkg print-architecture` 确认版本及架构。不要把测试包用于其他架构或强制忽略依赖。

## 下载和安装

1. 登录 GitHub，进入 [Actions](https://github.com/chen9751/luci-app-s1panel/actions/workflows/ui.yml) 的成功构建，选择 **s1panel-ipk-24.10.8-x86_64**。同一次构建中的 s1panel-test 仅供单独测试驱动。
2. 在电脑上解压。将两个 IPK 和 SHA256SUMS 上传至 OpenWrt 的新目录 `/tmp/s1-install`。可先在路由器上执行 `mkdir -p /tmp/s1-install`。
3. 以 root 登录 OpenWrt，在此目录执行以下命令。软件源需能访问，以便 opkg 补齐依赖。若校验失败，请重新下载。

```sh
cd /tmp/s1-install &&
sha256sum -c SHA256SUMS &&
opkg update &&
opkg install ./s1panel_0.1.0-1_x86_64.ipk &&
opkg install ./luci-app-s1panel_0.1.0-1_all.ipk
```

后台依赖 libusb-1.0-0、libjson-c5、libgcc1、libc、curl 和 ca-bundle。设置页依赖 luci-base 和 rpcd-mod-file。安装会注册开机启动、刷新 LuCI 目录缓存并重载 rpcd。首次安装默认关闭显示，坐标为空。升级时保留 /etc/config/s1panel。

## 直通和启用

先按 [USB 实测指南](usb-test.md) 记录回退设置。停用 Debian 原屏幕服务，仅把 04d9:fd01 直通给 OpenWrt。无需调整其他 USB、旁路由、代理或防火墙。若先运行过 s1panel-test，请退出测试程序以免占用接口。

重新登录 LuCI，进入 **服务 → S1 天气屏**，打开开关、填写纬度和经度并保存应用。示例为昆明市中心附近纬度 25.04、经度 102.71。坐标会作为 HTTPS 查询参数发送至 [Open-Meteo](https://open-meteo.com/)，可用城市中心代替家庭位置。免费接口按[使用条款](https://open-meteo.com/en/terms)供非商业用途使用。天气数据采用 [CC BY 4.0](https://creativecommons.org/licenses/by/4.0/)，气温取整，天气代码转换为图标。

LuCI 每 5 秒读取本地状态。关闭浏览器不影响运行。开机或修改坐标后立即请求，成功后默认每 15 分钟更新。失败后依次等待 1、5、15 分钟，再按 15 分钟重试。缓存只存在内存中，重启或切换坐标后失效。按观测时间和本地缓存时长限制为 60 分钟。无可用读数显示 −−°，未知天气代码只显示气温。

## 0.2.0 的运行控制

在「更新与屏幕」中保存并应用参数，服务按新配置启动。旧版配置缺少的参数使用默认值。

| 选项 | 默认 | 范围 |
|---|---|---|
| 天气更新间隔（分钟） `period` | 15 | 5–60 |
| 请求超时（秒） `timeout` | 10 | 5–60 |
| USB 单包超时（毫秒） `usb_timeout` | 2000 | 500–5000 |
| 启动后等待 USB（秒） `delay` | 1 | 0–10 |
| 空闲心跳间隔（毫秒） `idle` | 1600 | 800–2000 |
| 局部刷新 `partial` | 1 | 0–1 |

启用后可立即请求天气、预览 20 秒所选天气样例 或结束预览并整屏重绘。按钮仅对正在运行的进程生效，无需保存。预览不覆盖真实天气缓存，后台照常更新。请求进行中再次点击获取不会并发请求。页面轮询只读取状态。

启动及重连时设置方向并整屏绘制。之后按上下区域比较已成功发送的像素，局部传输失败时释放接口，退避重连，本次进程切到整屏。若观察到残影，可关闭局部刷新。保持心跳默认值 1600 ms，除非实测需要调整。USB 超时是单个报告的时间上限，过大会延长断线检测。计数在服务重启后归零。

## 0.3.0 布局和临时预览

「界面布局」可分别设置图标和数字的尺寸、横向和纵向偏移，以及字符间距、度数符号尺寸和纵向偏移。向右和向下为正。坐标偏移以各自半屏中心为基准，图标按天气形状微调。边缘保留 6 像素横向安全距离，半屏交界上下各留 4 像素。负数等较宽的读数自动缩小。

| UCI 字段 | 含义 | 默认值 | 范围 |
|---|---|---:|---|
| `icon_scale` | 图标缩放（%） | 90 | 60～100 |
| `icon_x` | 图标左右偏移 | 0 | -15～15 |
| `icon_y` | 图标上下偏移 | 16 | -30～30 |
| `temp_scale` | 数字缩放（%） | 100 | 70～110 |
| `temp_x` | 温度左右偏移 | 0 | -15～15 |
| `temp_y` | 温度上下偏移 | -16 | -30～30 |
| `gap` | 字符间距 | 4 | 0～10 |
| `degree_scale` | 度数符号缩放（%） | 70 | 50～100 |
| `degree_y` | 度数符号上下偏移 | 0 | -10～10 |

选择天气样例，点「预览 20 秒」试用当前表单中的布局。切换场景后再次点击即可重新计时。真实天气继续更新，超时或点击「结束预览并重绘」将恢复已保存布局。「恢复默认布局」只修改表单，点击「保存并应用」后才会持久化。升级时同时安装同一版本的两个 IPK，刷新浏览器缓存。

## 检查和回退

```sh
/etc/init.d/s1panel status
cat /var/run/s1panel/status.json
logread -e s1panel
```

USB 错误先核对设备归属和接口占用。证书错误先检查系统时间和 ca-bundle。HTTP 或网络失败先核对 DNS 和 HTTPS 连通性。不要关闭证书验证。USB 重连自动整屏重绘。停用时程序尝试清屏并释放接口。

回退时先在 LuCI 关闭并保存，或执行以下命令。需要保留设置时先备份 /etc/config/s1panel。

```sh
/etc/init.d/s1panel stop
opkg remove luci-app-s1panel
opkg remove s1panel
```

按原记录恢复 PVE 直通与 Debian 屏幕服务。实机颜色、方向、30 分钟静态显示、断网恢复和 24 小时稳定性仍需按 [验收清单](luci-app-s1panel.md) 逐项确认。

## 复现构建

在 Ubuntu 24.04 x86_64 上准备 Python 3.12、Pillow 10.4.0、gcc、make、cmake、curl、zstd、bzip2、tar 和 binutils。进入 openwrt 目录执行 `python assets/build.py`，再执行 `sh tests/sdk.sh`。脚本校验 SDK、libusb 与 json-c 源码，使用 SDK 交叉编译器和 ipkg-build 生成 build/ipk 下的安装包与校验值。开发测试依赖及完整命令见 [工作流](../.github/workflows/ui.yml)。
