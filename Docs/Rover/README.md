# 灰线车队、垂直起降飞机与 J7 喷气背包

[全域图](../Planning/Main.png) · [路线规划与飞行估时](../Planning/Planner.html) · [动物分布](../Fauna/Ranges/README.md) · [Main 实机检查数据](main-pie.json) · [自动化检查汇总](automation.json)

## 从农庄出发

[06 号改装车](MotorPool/TruckDay.png)在原底盘上加装分段护板、宽轮眉和前防撞架。可以从[车尾](MotorPool/TruckRearDay.png)检查货斗里的卷布和支撑杆，从[驾驶室](MotorPool/TruckCab.png)查看双表盘和开关护栏。双表盘是车内装饰，实时车速与档位在屏幕下沿显示。按 G 查看[跟车视角](MotorPool/TruckChase.png)。

![新版农庄南门车位与前方通道](SouthGate.png)

[新版农庄联调结果](../Integration/Main.json) 中的 `Rover` 记录了车位、行驶距离、五挡速度和操作断言。

经典布局实机画面 · [车头](Parked.png) · [驾驶室](Cab.png) · [第三人称](Chase.png) · [出门上路](Street.png)

进入 Main 后按 V 或 G，从两排田地之间向南走。橙黑色 06 号运输车停在南门内约 9 米处，车头朝南。使用 `-ClassicFarm` 启动时保留北门内原车位，车头朝北。靠近到车旁、人物站稳时按 F 上车。驾驶时不能启动喷气背包。停稳且车边有可站立的空地后，按 F 下车，恢复上车前的视角。

| 场景 | 移动 | 空格 | 左 Shift | 其他 |
|---|---|---|---|---|
| V 第三人称或 G 第一人称 | WASD | 跳跃 | 按住奔跑 | J 起飞，F 上车 |
| 06 运输车 | W 前进，S 倒车，A / D 转向 | 刹车 | — | G 切换驾驶室与跟车视角，按住鼠标中键环视，滚轮调整跟车距离 |
| J7 飞行中 | WASD 沿视角水平移动 | 上升 | 1.25 倍加力 | 左 Ctrl 下降，按 1–5 或滚轮换挡，G 切视角，J 关闭 |

## 在街边找车

主地图沿街停放了 447 辆可驾驶车辆，其中 25 辆在农庄中心 200 米内。五种车型按路宽和空位分配，使用固定随机种子，重新开局也能按熟悉的路线找车。Quest 上靠近车门按 **X** 上车，停稳再按 **X** 下车。

进入 Main 后，从农庄南门走到横街。面向城外时，向右绕到西侧街道能看到面包车和黄色出租车，向左绕到东侧街道能找到警车和家用车。公交车只停靠宽阔干道，最近的一辆在农庄西北侧。完好的街车都能驾驶，烧毁的残骸仍是路障。

走到车门旁站稳，看到车型提示后按 **F** 上车。按 **W** 前进、**S** 倒车、**A / D** 转向、**空格** 刹车，按 **G** 切换驾驶舱和跟车视角。停稳后按 **F** 下车。车门旁需要留出站立空间。公交车优先从右侧前门、后门下车。驾驶时前灯自动点亮，下车时熄灭。离开街区再回来，车会停留在本局最后停车的位置。

| 车型 | 识别特征 | 最高时速 | 主地图实机 |
|---|---|---:|---|
| 出租车 | 黄色车漆、棋盘格腰线和 TAXI 顶灯 | 76 km/h | [街景](StreetFleet/TaxiDay.png) · [驾驶舱](StreetFleet/TaxiCab.png) |
| 警车 | 前护杠、车门徽章和红蓝灯条，起步最快 | 91 km/h | [街景](StreetFleet/PoliceDay.png) · [驾驶舱](StreetFleet/PoliceCab.png) |
| 家用车 | 三种配色的旅行车，带车顶行李杆 | 72 km/h | [街景](StreetFleet/SedanDay.png) · [驾驶舱](StreetFleet/SedanCab.png) |
| 公交车 | 04 线路牌、双折门和分排座椅，转弯时给车尾留足空间 | 49 km/h | [街景](StreetFleet/BusDay.png) · [驾驶舱](StreetFleet/BusCab.png) · [夜间](StreetFleet/BusCabNight.png) |
| 面包车 | 两种配色，部分车顶绑有篷布包 | 63 km/h | [街景](StreetFleet/VanDay.png) · [驾驶舱](StreetFleet/VanCab.png) |

[StreetFleet](../../Source/AshFarm/Private/StreetFleet.cpp) 按街道切线和路宽安排停车位置，检查起步距离和车门旁的落脚点。[主地图检查](../../Tools/Rover/verify_street_fleet.py) 记录每辆车的开局位置，并选取每种车型中离农庄中心最近的一辆，检查乘降、驾驶、视角、车灯和跨区返回。通过 [集成入口](../../Tools/Integration/verify_main.py) 运行 `StreetFleet`，可在输出目录的 `StreetFleet/main-pie.json` 查看坐标和实测结果。

### 辨认路障

沿路新增 1,483 堆瓦砾和 500 辆报废车。路肩有[露筋混凝土](Aftermath/Rubble0Day.png)、[断墙碎砖](Aftermath/Rubble1Day.png)和[弯折钢梁](Aftermath/Rubble2Dusk.png)。开车时从靠近道路中心的一侧绕过大块残骸。

[轿车残骸](Aftermath/Wreck3Day.png)缺了车门，引擎盖向上翻折。[皮卡残骸](Aftermath/Wreck4Dusk.png)的货斗已经撕开。两者都不能驾驶。

通过[集成入口](../../Tools/Integration/verify_main.py)运行 [Aftermath](../../Tools/Rover/verify_aftermath.py)、[Roads](../../Tools/Rover/verify_roads.py) 和 StreetFleet，分别复查残骸分布与机位、道路通行和五款街车的乘降。

[街道导出脚本](../../Tools/Infected/export_roads.py)还会生成 `CityCrossings.inl`，给百老汇斜街、桥梁和隧道口留出通路。改动城市路网后执行 `python Tools/Infected/export_roads.py --check` 核对数据。

Quest 只绘制附近的瓦砾和车壳，碰撞范围保持不变。桌面启动时加 `-FarmMobileDebris` 可以复查这套显示逻辑。Aftermath 会检查出生点附近的绘制数量，以及换街区后当前机位对应的瓦砾或车壳是否出现。

## 驾驶武装载具和摩托车

[坦克车位](MotorPool/TankBay.png) · [飞机升空](MotorPool/VTOLFlight.png) · [街边摩托](MotorPool/BikeBay.png) · [Main 实机乘降和开火检查](MotorPool/main-pie.json)

从默认农庄南门出去，面朝城外时，向右沿横街找履带坦克，向左找双涵道飞机。优先停靠在离出口约 20 米的路肩。若上方有高架或车位被障碍物占用，系统会尝试同侧备选车位。靠近载具按 F 进入。坦克停稳或飞机降落后，再按 F 离开。

| 车型 | 行驶与视角 | 战斗与限制 |
|---|---|---|
| Kestrel 摩托 | 城市路肩随机出现。W / S 前后移动，A / D 转向，空格刹车，G 切换视角 | 无车载武器。最高约 95 km/h |
| Mastiff 坦克 | W / S 前后移动，A / D 可原地转向，空格刹车 | 移动鼠标转动炮塔，左键开火，G 切换瞄具。直击伤害 365，每发间隔 1.55 秒。5.65 米内无遮挡的其他敌人受到 175 点伤害 |
| Osprey 垂直起降飞机 | 按住空格起飞，W / S 前后移动，A / D 转向，左 Shift 刹车。松开升降键后悬停，按住左 Ctrl 降落 | 鼠标瞄准，按住左键连射，每发 70 点伤害。落地后才能离机，找平整、宽阔且无障碍的场地 |

两种车载武器均可攻击城市巨兽和感染者，不消耗背包弹药。瞄准巨兽时，准星上方显示名称与生命值，下方的短条表示冷却。命中敌人时准星周围出现琥珀色短线。若能看见目标却打不中，检查炮口前方是否有掩体。

摩托沿实际街段随机选点，附近已有三辆时暂停添加。每局最多 12 辆，达到上限后仅回收 560 米外、近期不可见且从未驾驶过的摩托。停靠位置仅在当前对局保留。

车辆沿用 [GreylineRover](../../Source/AshFarm/Private/GreylineRover.cpp) 的乘降与地面接触判定。[MotorPool](../../Source/AshFarm/Private/MotorPool.cpp) 处理车位、飞行和开火。[MotorPoolModels](../../Source/AshFarm/Private/MotorPoolModels.cpp) 为每个活动部位生成独立网格。摩托骑手使用专用坐姿模型，离车时恢复原角色及骨骼。运行编辑器自动化组 `AshFarm.Rover` 检查物理和操控。在 Main 停止 PIE 后执行 [verify_motorpool.py](../../Tools/Rover/verify_motorpool.py)，结果记录于 `Saved/MotorPool`。

[verify_fire.py](../../Tools/Rover/verify_fire.py) 在两局 Main 中分别用 `FarmSiege Ground` 和 `FarmSiege Air` 建立遭遇。脚本将载具移至测试街区，角色登车后使用正常的瞄准、开火和冷却路径，逐项核对首发扣血、击杀与弹数。集成脚本中的测试名为 `MotorPool` 和 `VehicleFire`。

### 车辆外观与昼夜检查

[打开四款车的实机对比](../NightWatch/Fieldbook.html#motor-pool)，点击 **Compare at dusk** 查看同一机位在傍晚的外观。拍摄位置取自当局车位。摩托按道路随机生成，骑行时使用戴头盔的独立坐姿模型。

车队使用同一套旧盆地金属材质。蓝灰车漆、锌钢、铜件、暗色橡胶和织物保留各自的粗糙度。曲面按车体截面展开 UV，车辆移动时磨损纹理随车移动。大灯与转动部件沿用游戏的车辆坐标和瞄准轴。

| 车辆 | 实景参考和建模重点 |
|---|---|
| Kestrel | 参考 [BMW R 1300 GS Adventure](https://www.bmwmotorcycles.com/en/models/adventure/r1300gs-adventure.html) 的高位风挡、裸露机械和侧箱比例。采用分层坐垫、轮辐、胎块、避震器、皮带与帆布边包。 |
| Mastiff | 参考 [The Tank Museum 的馆藏车辆](https://tankmuseum.org/tank-nuts/tank-collection?tpage=3) 的轮组和炮塔轮廓。12 个负重轮和 120 节履带分两组实例化，左右两组按各自的实际行程差速运动。 |
| Osprey | 参考 [Bell V-22](https://www.bellflight.com/products/bell-boeing-v-22) 的双侧布局与 [Airbus Fenestron](https://www.airbus.com/en/newsroom/stories/2022-07-safety-innovation-2-the-fenestron) 的环形进气唇。机舱有透明舱盖、骨架、坐席、仪表，机身两侧为带导流支撑的反转风扇。 |
| Truck 06 | 保留团队制作的车体、轮胎和悬挂。在车顶原有固定轨上增加备用轮、绑带和野外装备卷。 |

这些图片仅作比例与结构参考。新几何由 [MotorCoachwork.h](../../Source/AshFarm/Private/MotorCoachwork.h) 与车队生成器构建。执行 `MotorPool` 检查时，脚本分别在正午和傍晚拍摄四辆车，文件名为车型加 `Day.png` 或 `Dusk.png`。脚本还会检查履带实例数量、碰撞设置和原地转向时的链节位移。

[坦克瞄准 Railbreaker](MotorPool/TankHit.png) · [飞机瞄准 Storm Sail](MotorPool/VTOLHit.png) · [实机命中与击杀记录](MotorPool/vehicle-fire.json)

本轮两次定点测试中，坦克 4 发击败 1,400 生命值的 Railbreaker。Osprey 升至 15.7 米后，15 发击败 1,050 生命值的 Storm Sail。

## 开车去城区和旧盆地

默认车位朝南。开出南门，在第一条横街左转，向东行驶约 48 米，抵达 Q 线下方的南北干道。向南经过南场站可上 04 引道，向北穿过布鲁克林可到桥头和皇后区。路口转弯前先减速，桥隧内沿道路中间行驶，避开废车和护栏。切到驾驶室视角便于判断隧道净空和坡顶位置。

| 路段 | 怎么走 |
|---|---|
| 04 引道 | 从南场向南，下坡穿过检疫门架进入旧盆地。高差约 93 米，长坡段坡度约 37%，即 20.4° |
| 旧盆地 | 检疫站外沿有标记的土路向西绕行，再沿 04 路标接入盆底旧公路。断桥缺口需绕行 |
| 纽约四区 | 城区道路连接十座跨谷桥和两条隧道。向西可经布鲁克林桥到曼哈顿，向北可经皇后区跨谷到布朗克斯 |

四轮各自探测近处地面，坡度上限约 37°，可以沿旧盆地的斜坡和起伏路面行驶。遇到窄路缝，轮胎两侧都有支撑才能通过。桥下和隧道内按当前轮下的地面行驶。墙壁、过高台阶、陡坎和缺少支撑的断面仍会挡车。车身宽 2.08 米、高约 2.02 米，请给转弯和车门留出空间。

停稳后按 F 下车。系统沿坡面检查左右两侧和车头车尾，确认脚下有支撑、角色站得下、出车路径无阻挡。若车旁没有安全位置，先挪车再试。停车位置保留到本局结束。车斗上的补给箱用于外观，驾驶不会修改仓库库存。

## 用 J7 跨区

[起飞](Flight.png) · [五挡巡航](Cruise.png) · [越过布鲁克林](City.png) · [第一人称飞行](FlightEye.png)

从俯视模式直接按 J 也能进入探索并起飞。松开方向键后减速悬停。飞行条显示挡位、离地高度及当前和目标水平速度。第一人称隐藏背包，第三人称可见蓝青尾焰。起飞前确认上方开阔，低空和穿街时先降挡。离地达到约 350 米会限制主动上升，从楼顶飞过边缘时不会被拉回地面。靠近地面时按住左 Ctrl 可以落地，直接按 J 关机会下落。

| 挡位 | 水平巡航 | 飞行 1 公里约需 |
|---|---:|---:|
| 1 | 8 m/s | 125 秒 |
| 2（默认） | 16 m/s | 62.5 秒 |
| 3 | 30 m/s | 33.3 秒 |
| 4 | 55 m/s | 18.2 秒 |
| 5 | 90 m/s | 11.1 秒 |

估时按无遮挡的水平匀速计算。各挡使用相同的垂直升降控制，换挡只改变水平目标速度。背包可随时使用，无需从农场库存扣除燃料。

## 工程接入

合入新版农庄后，用 UE 5.8.3 在 Main 中通过 70 项运输车和飞行检查。运输车从南门内向前行驶 16.58 米后停车，随后完成倒车转向和下车。按角色水平位移和经过的时间测得五挡分别为 7.94、15.90、29.82、54.68、89.39 m/s。五挡加力测得 111.87 m/s，此时跟拍镜头和角色相距 4.01 米。上方的原始 JSON 为经典布局记录。编辑器仍会记录虚拟阴影贴图队列溢出警告，大场景的帧率取决于硬件和画质设置。

- 车辆在 Main 开局由 FarmSeason 注册给本地控制器，J7 在首次使用时挂到角色的 spine_03。静态网格和尾焰材质已放入项目打包目录，默认关卡和队友的角色蓝图沿用原文件。
- 若重建模型，分别在 Blender 后台执行 `Tools/Rover/build.py` 和 `Tools/Jetpack/build.py`。需要预览时在命令后添加 `-- --preview`。再用 UE PythonScript 命令行工具依次执行同目录下的 `import_rover.py`、`import_jetpack.py`。
- 编译 AshFarmEditor，运行 `AshFarm.Rover`、`AshFarm.Travel`、`AshFarm.Fauna`。在独立编辑器打开 Main、停止 PIE 后运行 [verify_main.py](../../Tools/Rover/verify_main.py)。它先验证开车，再调用 [flight_checks.py](../../Tools/Jetpack/flight_checks.py) 检查步行、飞行、换挡和降落。结果默认写入 Saved/Rover。

### 全图通行复查

[上版主地图分段驾驶实测](../Caldera/Ring/Checks.json)记录了原有路线的水平距离、最大车速、海拔和停车偏差。

- [源模型净空记录](road-clearance.json)覆盖 1,653 段街道、10 座桥、2 条隧道、百老汇和 04 引道。用 `python -B Tools/Rover/check_roads.py --out Docs/Rover/road-clearance.json` 复查。按路面实际曲线检查宽 2.08 米、高 2.10 米的中心通行带、地面支撑和建筑近景构件。动态物体、导入接缝和盆地地面另需实车检查。
- [实车路线脚本](../../Tools/Rover/verify_roads.py)在 Main 里运行 29 条路线，水平总长约 6.87 公里。保留穿过外域雕像拱廊的东西、南北两段，另在四区各增加一条住宅弯道。每段开始前重置车位，段内用正常驾驶逻辑行驶并刹停，记录偏差、最高车速和海拔范围。隧道核对下潜深度，04 引道测双向高差，桥头、隧道出口和旧盆地检查上下车。
- 在独立编辑器打开 Main、停止 PIE 后执行 [联调入口](../../Tools/Integration/verify_main.py)，设置 `ASHFARM_INTEGRATION_SUITES=Rover,Roads`。检查 `Saved/Integration/Roads/main-pie.json`。单独执行实车脚本时默认写入 `Saved/Roads/main-pie.json`。
