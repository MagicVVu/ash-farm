# 旱城街屋 · 墙面扫描材质

1,044 栋街屋使用 12 款墙面，每款 87 栋。下表按 UE 纹理数组的层号排列。每款使用 [Poly Haven 的 CC0 素材](https://polyhaven.com/license)，保留作者提供的 1024 × 1024 原图。每组三张 JPG 分别为漫反射颜色 `diff`、DirectX 切线空间法线 `nor_dx` 和遮蔽、粗糙度、金属度合图 `arm`。后两种按线性数据读取。

| 层 | 墙面 | 来源 | 作者 | 街屋数 |
|---:|---|---|---|---:|
| 0 | 斑驳旧墙纸 | [Decrepit Wallpaper](https://polyhaven.com/a/decrepit_wallpaper) | Rob Tuytel | 87 |
| 1 | 龟裂红漆 | [Peeling Painted Wall](https://polyhaven.com/a/peeling_painted_wall) | Dimitrios Savva | 87 |
| 2 | 露砖灰泥 | [Damaged Plaster](https://polyhaven.com/a/damaged_plaster) | Amal Kumar | 87 |
| 3 | 褪蓝横木板 | [Blue Painted Planks](https://polyhaven.com/a/blue_painted_planks) | Rob Tuytel | 87 |
| 4 | 脱落抹灰 | [Worn Plaster Wall](https://polyhaven.com/a/worn_plaster_wall) | Dimitrios Savva | 87 |
| 5 | 氧化波纹铁皮 | [Rusty Corrugated Iron](https://polyhaven.com/a/rusty_corrugated_iron) | Charlotte Baglioni | 87 |
| 6 | 黄土墙与旧木筋 | [Yellow Plaster 02](https://polyhaven.com/a/yellow_plaster_02) | Rob Tuytel | 87 |
| 7 | 分层浇筑混凝土 | [Concrete Layers](https://polyhaven.com/a/concrete_layers) | Amal Kumar | 87 |
| 8 | 钢筋外露的旧红墙 | [Rebar Reinforced Concrete](https://polyhaven.com/a/rebar_reinforced_concrete) | Amal Kumar | 87 |
| 9 | 风化竖木板 | [Worn Planks](https://polyhaven.com/a/worn_planks) | Dimitrios Savva | 87 |
| 10 | 破损赭色粗灰泥 | [Rough Plaster Broken](https://polyhaven.com/a/rough_plaster_broken) | Rob Tuytel | 87 |
| 11 | 灰白开裂水泥 | [Cracked Concrete Wall](https://polyhaven.com/a/cracked_concrete_wall) | Dimitrios Savva、Rico Cilliers | 87 |

## 分配与复查

[楼栋表](Parcels.json)记录地块、中心坐标、用途和材质层。分配时先打乱街屋顺序，优先把不同的墙面放到相邻楼栋。固定种子 423 让同一局和重新启动后的外观保持一致。角楼、斜街、老街三联宅都按实际建筑轮廓取样。农庄附近 35 栋街屋涵盖全部 12 款。

- 移动街屋后，用带有 NumPy 和 Pillow 的 Python 运行 [wall_layout.py](../../../Tools/M04/Warehouse/wall_layout.py)。生成器检查全部 35,856 片外墙的四角是否落在所属楼栋内，并写出 [分配图](Parcels.png)和楼栋表。2048 方图使用灰度值 0 至 220，每级递增 20。地址图采用线性、最近邻采样，关闭 mip。
- 在 UE 5.8 PythonScript 命令行工具执行 [import_wallpapers.py](../../../Tools/M04/Warehouse/import_wallpapers.py)，更新分配图和两种原墙面材质。只有替换了原始扫描图时才需要在该进程设置 `ASHFARM_REIMPORT_WALL_SCANS=1`，重建颜色、法线和 ARM 三组数组。工程内已包含导入资产。
- 渲染编辑器打开 Main，停止游玩后执行 [verify_wallpapers.py](../../../Tools/M04/Warehouse/verify_wallpapers.py)。单独运行会把结果写到 `Saved/StreetWalls`。实机中核对 [12 款近照与射击效果](../../../Docs/Wallcoverings/index.html)。检查转角的图案、色调和尺度，确认夜间的店内灯光能透过完好的玻璃。
