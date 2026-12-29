# S1 天气屏素材与预览

- [Meteocons v2 彩色静态 SVG](https://github.com/basmilius/meteocons/tree/0ccc40fcff96ac10e325b53d138fed27c4d18afa/production/fill/svg-static) 来自 Bas Milius，保留 [MIT 许可](Meteocons-LICENSE.txt)。icons 中存放 20 枚原始文件。
- [Nunito 可变字体](https://github.com/google/fonts/tree/d50d12f162efc7bde4ce60f64b03949c56c9f317/ofl/nunito) 以 Nunito.ttf 保存，保留 [SIL OFL 1.1](Nunito-OFL.txt)。生成时将 wght 设为 800。设备只需字形蒙版。
- Windows PowerShell 5.1 下运行 `./render.ps1` 可从本目录原始 SVG 重新生成黑底 atlas.png。脚本只支持选定的图形子集，雾线使用浅蓝灰色。图集按文件主名排序，每格 512 × 512。常规构建直接读取仓库中的图集。
- [生成脚本](build.py) 截取可见区域，缩小到 150 × 150 以内，提亮雨滴，调整阴天云层颜色，并将冰雹和闪电组合。天气表每行依次为夜间、白天。未知代码保留温度，数据失效使用 127 作为内部标记，显示 −−°。
- 字形按 136、104、74 px 三档生成。按墨迹宽度选择首个能放下整组的档位，保留 5 px 字间距。度数符号等比缩小，负号缩短并对齐数字中线。显示范围为 −99° 至 99°，由调用方先执行四舍五入，半度远离零。

## 离线构建与核对

在 openwrt 目录执行。开发机需 Python 3.12 或 3.13、Pillow 10.4.0 和 C99 编译器。无需联网获取素材。

```sh
python assets/build.py
cc -std=c99 -Wall -Wextra -Werror -Ibuild -Is1panel/src s1panel/src/ui.c tests/frame.c -o build/frame
python tests/check.py ./build/frame
./build/frame 0 1 26 > build/sunny.rgb565
```

生成的 build/assets.inc 包含 RGB565 图标、8 位字形和天气表。tests/preview 里的 PNG 为 RGB565 还原结果。测试按 SHA-256 逐帧比对 C 输出和 Python 参考图，并检查全部天气代码的昼夜组合和温度边界。逻辑帧为 170 × 320，小端序，每帧 108800 字节。USB 扫描方向转换留给驱动层。
