# luci-app-s1panel

为 ACEMAGIC S1 的 170 × 320 竖屏开发 OpenWrt 天气显示插件。上半屏显示彩色静态天气图标，下半屏显示白色大号摄氏温度，纯黑背景。

**0.3.0-1 布局测试版**　使用 OpenWrt 24.10.8 x86_64 SDK 构建。首次安装默认关闭，填写坐标并启用后，进入「界面布局」调整图标、温度和度数符号。选择六种天气样例之一，点击「预览 20 秒」可在屏幕上试用未保存参数。满意后再保存并应用。

0.2.0-2 已在 ImmortalWrt 24.10.6 x86_64 上点亮并显示实时天气。新版布局和长期稳定性待实机验证。

[安装两个 IPK 与使用说明](docs/install.md) · [驱动测试与回退步骤](docs/usb-test.md) · [GitHub Actions 构建下载](https://github.com/chen9751/luci-app-s1panel/actions/workflows/ui.yml)

## 默认布局预览

![天气显示样例](openwrt/tests/preview/overview.png)

每格为 170 × 320 原尺寸，灰色间隙仅用于分隔预览。上排为晴天、晴夜、少云、降雨和雷暴，下排为降雪、阴天、夜间阵雨、雷暴伴冰雹及无数据。数值为排版测试样例。

[单屏 PNG](openwrt/tests/preview) · [图标总览](openwrt/tests/preview/icons.png) · [素材来源与构建方法](openwrt/assets/README.md) · [C 绘制代码](openwrt/s1panel/src/ui.c)

## [开发步骤与验收准则](docs/luci-app-s1panel.md)

1. 用 Meteocons 和 Nunito ExtraBold 生成 170 × 320 原尺寸预览。
2. 用 C 和 libusb 在 OpenWrt 24.10.x x86_64 上验证 RGB565 整屏输出与心跳。
3. 接入 Open-Meteo，默认每 15 分钟更新一次，验证断网和缓存过期行为。
4. 构建 s1panel 后台服务和 luci-app-s1panel 设置页两个 IPK。
5. 实机检查远距离可读性，完成 24 小时稳定性测试。

## 移植参考

以下文件原样取自 [acemagic-s1-lvgl-panel](https://github.com/chen9751/acemagic-s1-lvgl-panel/tree/b394d4abfd81f7b47a8f7070cc8466af51dd1d9e)。保留原目录以便从开发文档跳转。

- [lcd_device.js](drivers/legacy/lcd_device.js) 定义 LCD 命令、报告头和像素分包。原作者 Tomasz Jaworski，许可见 [GPL-3.0](LICENSES/GPL-3.0.txt)。
- [s1_lcd_runner.js](drivers/s1_lcd_runner.js) 包含 USB 接口选择、心跳和扫描方向转换。逻辑坐标 (x, y) 对应硬件坐标 (y, 169 − x)。

这两份 JavaScript 文件仅供阅读和移植。OpenWrt 端按开发文档在 `openwrt/` 下独立实现，无需安装 Node.js、LVGL 或 SDL。
