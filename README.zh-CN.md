# Ash Farm · 中文开发与操作手册

[English home](README.md) · [Quest 3S 头显直接运行](README.md#quest-3s) · [Windows 下载与运行](README.md#windows-pc) · [PCVR 连接](README.md#pcvr) · [首次互动演示](README.md#first-harvest)

课程展示用的 Quest 3S 已安装 Ash Farm。在头显的应用库中打开游戏即可，找不到时切换到「未知来源」。无需重新安装 APK。桌面试玩请下载 Windows 发行包，完整解压后运行顶层的 `AshFarm.exe`。以下保留了各阶段的开发记录，早期截图和里程碑说明可能与当前版本不同。

**首次操作手册**　首次进入 Main 时会自动显示英文手册。Quest 上按 `A` 下一页、`B` 上一页，也能用右扳机点选。按右握键关闭，收枪后再按右握键打开背包，选 **Controls** 重看。桌面端滚轮浏览，点 **Close** 关闭，从农场视角底部的 **Guide** 重看。[手柄手册首页](Docs/VR/Controls.png) · [键鼠手册](Docs/VR/Keyboard.png)

**桌面键鼠**　靠近载具按 `F` 上车，停稳后再按 `F` 下车。按 `G` 切换第一人称或驾驶舱视角，`B` 开关随身背包，`I` 预览或取消建造避难屋。

**徒步蹲伏**　第一人称和肩后视角都可以按住 `Ctrl` 蹲下，配合 `WASD` 蹲走，松开后站起。头顶空间不足时会保持蹲姿，走出障碍物后自动起身。喷气背包和飞机仍用左 `Ctrl` 下降。

**沿街搜寻**　从农庄南门出去，绕开[瓦砾和报废车](Docs/Rover/README.md#在街边找车)，靠近完好的街车按 `F` 或 Quest 的 `X` 上车。进屋后对准柜门或抽屉按 `E` 打开，再对准物品按 `E` 拾取，Quest 用右扳机。柜台、餐桌和货架上的物资可以直接拿走。[查看全部物资和获取途径](Docs/Supplies.md)

**上楼探索**　沿街住宅从 `STAIRS / UP` 左侧上楼，在平台右转折返。大厦入口找蓝灯标记的 `LIFT`，走近按 `E`，点击楼层即可抵达。[18 张实机图](Docs/Storeys/index.html) · [楼层与路线](Docs/Storeys/README.md) · [启动建筑巡览](查看建筑内饰.cmd)

**街屋墙面与射击破窗**　[十二种墙面与射击前后实机对照](Docs/Wallcoverings/index.html)。按 `G` 进入第一人称，按 `1` 拿出卡宾枪，瞄准玻璃后按鼠标左键击碎窗格。`H` 只用于治疗。

**Quest 3S · 独立版**　日常测试默认使用 APK。通过 USB [打包安装](Docs/VR/README.md#standalone-quest-3s) 后，在头显应用库的「未知来源」中打开 **Ash Farm**，可拔线游玩。左摇杆行走，按住左侧键看状态，右摇杆分段转向。持枪时单击右侧键开镜，再按一次收镜。空手、持刀或拿着食物时，右侧键开关背包。右扳机对准物品时拾取，对准设施或面板时交互，其余时候使用武器。A、B 各对应一个可自选的武器槽，再按同一个键收起。按下右摇杆换弹。

**随身背包**　先收枪，按右侧键打开背包，点 A 或 B 槽换装。对准食物、瓶装水或成熟作物扣右扳机，手上的武器会收起。按 A 吃喝一份，按 B 收好余量。键鼠用 `E` 拿取，`1` 和 `2` 分别对应这两种操作。打开[背包和物资图解](Docs/Supplies.md)查看来源和操作。

**浇水和建造**　新播种的田在 0% 和 50% 时各浇一瓶背包里的水。开局六块田已经浇过第一轮，随身六瓶刚好够补一次。点背包里的 **Build** 查看设施和所需建造材料，温室在田边安装。

**Touch 左手柄**　移动时按住左扳机冲刺，按住左侧键查看生命、体力、饱食度、水分、弹药和医疗包。上车或起飞时先松开两个按键并让摇杆回中，再按需要的键。

| 状态 | 左扳机 | 左握把（侧键） |
|---|---|---|
| 步行 | 推动左摇杆时按住冲刺 | 按住查看状态，松开隐藏 |
| 地面载具 | 按住氮气加速，转向变缓，画面轻微抖动 | 按住看车后，松开回到驾驶舱 |
| 喷气背包、垂直起降飞机 | 按住向前加速，左摇杆仍能调整方向 | 每按一次升一挡，五挡后回一挡 |

**Touch 载具与飞行**　靠近载具按 X 上车，左摇杆前后行驶、左右转向，松开扳机并让摇杆回中刹车。停稳或着陆后按 X 下车。步行时按 Y 开启喷气背包，左摇杆水平移动，右摇杆上下升降。向下推至着陆会自动关闭，高处再次按 Y 会立即关闭并下坠。

**Quest 3S · 可选 PCVR 测试**　电脑打开 Meta Horizon Link，戴上头显，在快捷设置中打开 Link 并连接电脑。双击 [Play-Quest-PCVR.cmd](Play-Quest-PCVR.cmd) 增量编译并启动主地图，或在 UE 里选择 VR Preview。使用电脑渲染时无需重新安装 APK。普通启动保留桌面键鼠。[手柄操作与测试路线](Docs/VR/README.md#touch-controls)

新版基地里，站上指挥塔或东侧楼群的升降台，扣右扳机打开楼层面板，再指向目的地扣一次。医疗楼一层走到乔伊面前可用同样的方式对话或免费治疗。六块田开局都有作物，收获后可在空田选择 **Lab seeds** 播种已解锁的研究种子。

**帝国大厦的盘塔巨蛇**　[Spire Viper 实机图](Docs/NightWatch/Fieldbook.html#spire-viper) · [战斗说明](Tools/CitySiege/SpireViper.md)。从曼哈顿帝国大厦西侧广场接近，看到颈褶张开就往侧面走出亮绿色的圈。等毒液消散再回到原位。命中蛇头、颈部或盘绕的蛇身都能削减同一条生命值。

**城市巨兽**　[裂轨者与风帆兽实机图](Docs/NightWatch/Fieldbook.html#relay-siege)展示了 Railbreaker 双拳砸楼和 Storm Sail 的空中雷击。靠近警戒圈时尽快离开落点，击退巨兽后再到中继楼旁修复。

**灰线站物资簿**　[界面实机图](Docs/NightWatch/Fieldbook.html#field-ledger)展示了选井、种植、建造、库存和野外装备。按 `B` 或鼠标中键看随身物品，管理视角的 **Stock** 查看农庄仓库。

**生存操作**　持枪时左键射击，右键单击切换瞄准。按 E 使用设施、领取补给或反制，按 F 上下车。在空中关闭喷气背包后人物会坠落，按 J 点火减速，按住左 Ctrl 安全落地。南北门 20:00 关闭，门侧按 E 放行。守住门口的同时留意侧墙与农田。[English field guide and Main checks](Docs/Survival/README.md)

**夜间防守与城市远征**　南门外按 `T` 预览或切换无限弹药的机枪和激光塔，左键部署，右键取消。20:00、22:00 和午夜各有 80、112、144 只感染者进攻，一夜合计 336 只。到门外横街找坦克与垂直起降飞机，按 `F` 上车，在城里击退巨兽，再用木料修复中继楼。[防守与维修指南](Docs/NightWatch/README.md) · [十种城市动物](Docs/Fauna/CityWildlife.md) · [巨兽与中继楼](Tools/CitySiege/README.md)

**灰线巡护机器人**　按 `V` 查看初版 Manny 的白色面甲和机械手，以及灰蓝工装、红围巾、肩带电台与腰包。按 `K` 戴上或取下装饰用半面具，按 `G` 切换第一人称，按 `J` 启用喷气背包。骑摩托车时沿用上车前的夹克配色和面具状态。[角色与南门实机图](Docs/NightWatch/Fieldbook.html#survivor) · [车辆昼暮对比](Docs/NightWatch/Fieldbook.html#motor-pool) · [角色建模与来源](ArtSource/Survivor/README.md)

**探索更新**　[运输车](Docs/Rover/README.md)可经 04 引道往返城区和旧盆地。感染者能追进沿街店铺，角色成功返场会自动补满已持有武器的弹药。

**第一人称战斗**　进入 Main，按 `G` 切第一人称。开局五种武器全部解锁，默认 A 为 30 发连射卡宾枪、B 为火箭筒。火箭弹撞上障碍物会爆炸，4.6 米内的火花也会伤到自己。可在背包换上 Desert Eagle、激光炮或野战刀。到农场水泵东侧的 `ARMORY` 箱前按 `E` 补充弹药和医疗包。滚轮切换已装备的两把武器，中键打开背包。[武器、生命与操作说明](Docs/Arsenal/README.md) · [第一人称启动](查看生活区.cmd)

**城市探索**　在南门货场找矮墙，面向墙按 `W + 空格`。离开基地步行进入纽约街区后，注意四类感染者的攻击预警。[基地实景、翻越与城区敌人](Docs/Streets/README.md)

**协作前请先读 [项目视觉规范与实机检查方法](agent.md)。** 使用 AI 工具时，请从仓库根目录打开项目。若工具不支持仓库指令，请将 `agent.md` 加入会话上下文。

基于 Unreal Engine 5.8 的单机模拟经营项目。灰线种子保全站位于布鲁克林南部，种植床和仓库都可以选中、交互。种子存放在农场仓库，水和食物可随身携带，建造与升级使用同一个材料计数，登记台和货架随库存变化。团队验收版本为 UE 5.8.4。

[全域规划图](Docs/Planning/Main.png) · [矢量版](Docs/Planning/Main.svg) · [离线标点、量距和群落筛选](Docs/Planning/Planner.html) · [灰线 06 运输车](Docs/Rover/README.md)

[新版农庄](Docs/Farmstead/README.md) · [可进入的建筑](Docs/Farmstead/Interiors/README.md) · [玩家住所](Docs/Farmstead/Lodge/README.md)　按 Play 后装配农庄、六块田和遗种研究室。用 `-ClassicFarm` 启动可切回原农场布局。队友的城区内饰和旧盆地三座领地在两种布局中都保留。

**遗种研究室**　沿南侧蓄水罐、北门货棚和东北高架寻找三只样本箱。靠近按 E 取样，回到研究室投递并鉴定，分别解锁土豆、玉米和红甜菜。鉴定前请给整批种子留足仓容。

[合并后的主地图检查记录](Docs/Integration/Main.json) · [新版南门车位](Docs/Rover/SouthGate.png) · [复测脚本](Tools/Integration/verify_main.py)　这次在 UE 5.8.3 的 Win64 编辑器中分两轮完成 7 组、568 项检查。第一轮验证运输车、飞行、六块田、住宅和遗种研究。修复农庄替换地形时误关盆地地面的问题并重编后，复测旧盆地、城区和动物。原有模块文档保留各自的测试版本与截图。

[旧盆地 · 外域雕像与环形遗迹](Docs/Caldera/README.md) · [启动旧盆地](查看旧盆地.cmd)　Main 游玩时也可在开发控制台输入 `FarmBasin` 远看外域雕像。用 `FarmTide 12` 到西北圣所，按 E 接通水电，在北门祭台挑战冠蚀守望者。

[盆地布局与三座祭台](Docs/Caldera/Plan.svg) · [挑战窥星母鳐](查看观测宫.cmd) · [挑战熔脊铸王](查看螺旋高炉.cmd)　开发控制台用 `FarmTide 4` 和 `FarmTide 5` 到达两翼祭台，步行按 E 开始挑战。

[雕像与三地实景](Docs/Caldera/Fieldbook.html) · [地形与巡哨详图](Docs/Caldera/Territories.svg) · [选择领地入口](选择领地入口.cmd) · [实机画面对比](Docs/Caldera/Compare.html) · [帧时间对照](Docs/Caldera/FrameTimes.md)　用 `FarmTide 6` 至 `FarmTide 11` 依次抵达三组工坊与哨塔。遇到巡哨橙圈可按 E 反制，或跑出攻击范围。

[生态入侵预览](查看生态入侵.cmd) · [孢巢及远征路线](Docs/Caldera/Route.svg)　在开发控制台输入 `FarmTide 1` 到检疫站、`FarmTide 2` 到东部菌林、`FarmTide 3` 到高炉北面的孢巢。

[M02 验收记录](M02_验收记录.md)

[日晷小屋、周转仓与第一人称](Docs/Homestead/README.md) · [第一人称启动](查看生活区.cmd)

[M03 验收记录](M03_验收记录.md) · [M03 操作与交接说明](M03_交接说明.md)

[M04 仓库逻辑、建模接入与验收步骤](M04_仓库接入.md)

[M05 输入与交互接入和验收](M05_交互接入.md)

[M06 设施组件与建造接入和验收](M06_交接说明.md)

[M07 消息订阅、农场提示与库存预警](M07_交接说明.md)

[M08 灰线终端](M08_交接说明.md) · [验收记录](M08_验收记录.md)

[M09 时间与游戏规则](M09_交接说明.md) · [验收记录](M09_验收记录.md)

[M10 农业组派工](M10_交接说明.md) · [验收记录](M10_验收记录.md)

[M11 旧版交易站存档](M11_交接说明.md) · [M12 全局灾害与防护](M12_交接说明.md) · [联合验收记录](M11_M12_验收记录.md)

[灰线动物志 · 全图栖息地与刷新](Docs/Fauna/Ranges/README.md) · [初版八个族群](Docs/Fauna/Clans/README.md) · [初版族群实机视频](Docs/Fauna/Clans/Observation.mp4) · [生态调研](Docs/Fauna/生态调研.md) · [首期动物](Docs/Fauna/动物系统.md) · [飞行动物与末日异兽](Docs/Fauna/Frontier/README.md)

## 打开项目

首次拉取整合分支后，使用 Unreal Engine 5.8 构建 `AshFarmEditor` C++ 模块。工程、地图、蓝图和全部仓库网格均已入库，无需安装 Blender 或重新导入 FBX。

- **旱城农场**　双击 [查看旱城农场.cmd](查看旱城农场.cmd)，在编辑器里俯瞰农场街区。点击 Play 从农庄开始。先看[城区交通图](Docs/Look/NYC.svg)，再沿 Q 线向北探索市区或向南去[旧盆地](Docs/Caldera/Plan.svg)。
- **建筑内饰**　双击 [查看建筑内饰.cmd](查看建筑内饰.cmd)，从帝国大厦门前开始[第一人称巡览](#建筑内饰巡览)。按 Page Down 去下一站，按 Page Up 返回上一站。
- **生活区**　双击 [查看生活区.cmd](查看生活区.cmd)，或在 Main 游玩时按 G 进入第一人称。鼠标控制朝向，WASD 行走，对准可用目标后按 E。面向灰线仓库，左边 03 号周转仓可扩容和收获，右边 01 号住宅床头能控制室内灯和休息。再按 G 回到原视角。

- **徒步探索**　Windows 下双击 [查看星环废土.cmd](查看星环废土.cmd) 从农场开始游玩。点一下游戏画面，WASD 行走，方向键或按住中键拖动转向，滚轮切换两个装备槽，V 切换探索和农场视角。工程已打开时，启动器只切回原窗口，在 Main 的 Play 中按 V 即可。路边的琥珀灯标出岔道。
- **查看模型**　Windows 下双击项目根目录的 [查看仓库内部.cmd](查看仓库内部.cmd) 可以从干燥间前的主通道开始模拟。双击 [查看灰线仓库.cmd](查看灰线仓库.cmd) 会从室外入口开始。按住鼠标右键配合 WASD 移动，左侧门内的登记台会显示本局库存。工程已经打开时，再次双击会切回原窗口。
- **试玩交互**　打开 `AshFarm.uproject`，在默认地图 `/Game/0_/Maps/Main` 中选择 Play。经营视角下左键选中仓库后按 E 或直接右键查询，结果显示在 Output Log。按 I 预览[避难屋](Docs/Look/FieldShelter.png)，在绿色占地框处左键确认，消耗 4 份建造材料。建好后可从四面穿行。选中床位后按 U 升级温室，消耗 3 份建造材料。
- **昼夜交替**　每天从午夜计时，第一天从 06:00 开局。1 倍速下，一昼夜对应现实 60 分钟。开局后约 15 分钟到正午，30 分钟到黄昏，45 分钟到午夜。可在农场视角顶部切换 2 倍或 4 倍速，暂停时日月和阴影也会停下。
- **种子补领**　胡萝卜或卷心菜种子耗尽时，去电台或仓库种子页补领一粒。研究作物到鉴定台补领。
- **防灾与维修**　第 2 天中午开始轮换酸雨、沙暴和辐射。点击「灾害防护」查看耐久与减伤，或选中受损床位安排工人维修。开发版控制台可用 `FarmDisaster AcidRain 120` 立即触发酸雨，`FarmDisaster End` 结束灾害。
- **徒步与飞行**　V 切换第三人称探索，G 切换第一人称。步行时空格跳跃，按住左 Shift 奔跑。J 开关喷气背包，WASD 水平飞行，空格上升，左 Ctrl 下降，左 Shift 加速。关闭背包会恢复重力。
- **喷气背包换挡**　飞行中按主键区 1–5 直接换挡或用滚轮调节。五挡水平巡航速度依次为 8、16、30、55、90 米/秒，默认二挡。建议在农场和楼间低空使用一、二挡，升到开阔空域后再加速。
- **驾驶运输车**　在 Main 按 V 或 G，沿两排田地间的主路向南走。06 号车停在南门内，经典布局保留北门车位。靠近按 F 上车。W / S 前进倒车，A / D 转向，空格刹车，G 切换座舱与跟车视角。停稳后按 F 下车。
- **观察动物**　在 Main 点击「动物志」，按「地栖动物」「飞行动物」「末日异兽」查看附近活跃家庭、最近栖息地方向和时段。纽约四区、引道、农场与旧盆地共有 10 种生物、214 处候选栖息地。附近 190 米内按时段和物种选群，全图同时最多 7 群、24 只，其中异兽最多 1 群。点击「看全群」观察带幼和护巢，点「看幼体」切到近景。个体记录在本局内保留。按 Esc 退出，按 V 徒步探索。白天可在折光门北台寻找星枝鹿，在方舟断脊寻找锈翼鸢。

![灰线种子保全站前场](Docs/Look/Forecourt.png)

[早期场景延时 · 从清晨到次日清晨](Docs/Look/DayCycle.mp4)

同一机位的 [清晨](Docs/Look/Dawn.png) · [正午](Docs/Look/Basin.png) · [黄昏](Docs/Look/Dusk.png) · [暮光](Docs/Look/Twilight.png) · [夜间](Docs/Look/Night.png)

[山谷月色](Docs/Look/Moon.png) · [逆光山谷](Docs/Look/Valley.png) · [沙暴](Docs/Look/Storm.png) · [种植床与终端](Docs/Look/Farm.png) · [晴天折光门](Docs/Look/Gate.png)

## 建筑内饰巡览

Windows 下双击 [查看建筑内饰.cmd](查看建筑内饰.cmd) 会打开 Main 并启动游玩。工程已打开时，启动器只切回原窗口。请在 Main 停止游玩，启用 Python Editor Script Plugin，从 **工具 → 执行 Python 脚本** 运行 [preview_rooms.py](Tools/M04/Warehouse/preview_rooms.py)。

巡览共 **20 站**。点一下游戏画面，用鼠标转向，按 WASD 从街边走进建筑。**Page Down** 和 **Page Up** 在各站门前循环切换。点击编辑器的停止按钮可结束巡览。平时游玩也能按 G 切到第一人称，自行从街上进门。高楼开放首层，上层保留外景。

| 站次 | 可以看到什么 |
| --- | --- |
| 1–5 | [帝国大厦的飞艇撤离厅](Docs/Look/CityEmpireHall.png)、[克莱斯勒大厦的车辆检修间](Docs/Look/CityChryslerHall.png)、[世贸一号的通信中继站](Docs/Look/CityTradeHall.png)、[熨斗大厦的报纸印刷间](Docs/Look/CityFlatironHall.png)、[时代广场的 42 台演播室](Docs/Look/CityStudio.png) |
| 6–10 | [剧院观众席](Docs/Look/CityAuditorium.png)、[医院急诊分流区](Docs/Look/CityTriage.png)、[车站大厅](Docs/Look/CityConcourse.png)、[市政厅](Docs/Look/CityCouncil.png)、[机场航站楼](Docs/Look/CityTerminal.png) |
| 11–20 | [洗衣铺](Docs/Look/CityLaundry.png)、[杂货铺](Docs/Look/CityMarket.png)、[药房](Docs/Look/CityPharmacy.png)、[无线电工坊](Docs/Look/CityRadio.png)、[家庭食堂](Docs/Look/CityKitchen.png)、[旧书室](Docs/Look/CityLibrary.png)、[宿舍](Docs/Look/CityDorm.png)、[休息厅](Docs/Look/CityLounge.png)、[育苗间](Docs/Look/CitySeedlings.png)、[净水站](Docs/Look/CityPurifier.png) |

四区共有 **1,044 栋普通建筑**开放首层，其中住宅 933 栋、办公塔楼 111 栋。站在[街对面](Docs/Look/CityShopRow.png)能从褪色的店招认出杂货铺和宿舍，抬头可以看到[碎裂的窗格和封窗木板](Docs/Look/CityUpperWindows.png)。走近[街边入口](Docs/Look/CityEntrance.png)，门框旁留着[旧门牌与对讲机](Docs/Look/CityDoorbell.png)。进门后可以查看货架上的配给箱、工作台上的仪表和后间的铺位。

生成街区时按地块坐标从十套内饰中随机选取，带固定招牌的店铺按用途布置。重新开局，同一栋房子的布局保持不变。

离开巡览路线后，可以沿[营地的折返坡道](Docs/Look/CityCamp.png)上到[观察岗亭](Docs/Look/CityLookout.png)，也可以去旧盆地，从粮仓南侧沿装货坡道进入[料斗下方的检修间](Docs/Look/GrainRefuge.png)。

## 纽约废城与南部旱谷

从城区沿 04 号引道下行，街头的低频回响会渐渐让位给旧盆地的弦乐。回到农场后，两段配乐都会淡出。戴上耳机可以按声音方向分辨附近的感染者、变异兽和巨型怪物。[区域配乐、怪物音效与试听路线](Tools/Audio/README.md)

九种载具各有启动、持续运转、加速和熄火声。切换驾驶视角时引擎会继续运转。Desert Eagle、卡宾枪和火箭筒可以听到换弹及空仓声，激光炮过热时泄压，冷却后复位。柜门、抽屉、手持食物、装包、饮水、灌溉和五种作物均有对应的声音。[交互音效、素材来源与测试](Tools/Audio/README.md#hands-engines-and-equipment)

沿农庄主路走到田边，踏上跨渠钢板和木栈道，可以听出地面变化。冲刺时脚步加快，持续奔跑后开始喘气。蹲行时脚步变轻，翻墙时依次听到手撑墙沿、蹬墙和落地声。受伤、倒地和复活也有各自的反馈。[人物动作音效与试听路线](Tools/Audio/README.md#player-movement)

[查看居民区.cmd](查看居民区.cmd) 可以俯瞰[布鲁克林的连续弯道](Docs/Look/CityBrooklynBends.png)。街巷在院落前分岔，楼门朝向不同街面。沿街能看到[错落的楼群](Docs/Look/CityBrooklynRoofs.png)和[皇后区的折返支路](Docs/Look/CityQueensLanes.png)。向北可见[皇后区的低层坡屋](Docs/Look/CityQueensRoofs.png)、[哈莱姆的阁楼](Docs/Look/CityHarlemRoofs.png)和[布朗克斯的内院住宅](Docs/Look/CityBronxCourts.png)。1,166 栋住宅中有 233 栋已[完全坍塌](Docs/Look/CityRuin.png)，在[交通图](Docs/Look/NYC.svg)上以赭色标出。

[查看纽约地标.cmd](查看纽约地标.cmd) 从中城高处打开。沿途可查看[帝国大厦](Docs/Look/CityEmpire.png)、[克莱斯勒大厦](Docs/Look/CityChrysler.png)、[世贸一号](Docs/Look/CityTrade.png)、[熨斗大厦](Docs/Look/CityFlatiron.png)与[布鲁克林桥](Docs/Look/CityArch.png)。[夜间实录](Docs/Look/CityPower.mp4)展示时代广场的故障灯牌和街面投光。

灰线农场占据布鲁克林南部的八个网格单元。从南门出发，沿西侧货运路向北，到北街后右转。经典农庄可直接出北门右转。沿街向东走到 [Q 线国王公路站西侧坡道](Docs/Look/NYC.svg)。沿高架下的道路向北走，在[布鲁克林桥](Docs/Look/CityBridge.png)所在的横街左转，向西过桥进入曼哈顿。继续向北可经[中央公园](Docs/Look/CityPark.png)前往[布朗克斯](Docs/Look/CityBronx.png)。东侧的皇后区有拉瓜迪亚和[肯尼迪机场](Docs/Look/CityJFK.png)。

![布鲁克林农场与相邻街区](Docs/Look/FarmBlock.png)

向南沿高架步行，经过[南场站](Docs/Look/CityMetro.png)，按 **04 BASIN** 路牌下坡，经[检疫站](Docs/Look/Approach.png)进入旧盆地。顺着[盆地步行图](ArtSource/Greyline/Preview/ExpeditionMap.svg)可到折光门、方舟残骸和晶簇陨坑。返程沿 **04 CITY** 上坡回到布鲁克林。

[农场街口](Docs/Look/FarmStreet.png) · [全城俯视](Docs/Look/CityPlan.png) · [曼哈顿天际线](Docs/Look/City.png) · [中城](Docs/Look/CityMidtown.png) · [干谷](Docs/Look/CityDryValley.png) · [峡谷](Docs/Look/CityGorge.png)

城市按游戏步行尺度改编自[纽约行政区](https://data.nyc.gov/City-Government/Borough-Boundaries/gthc-hcne)和 [MTA 线网](https://www.mta.info/maps)。[源模型净空检查](ArtSource/Greyline/Checks/ny_clearance.json)覆盖 72.570 公里街道、百老汇斜街、10 座公路桥、2 条隧道和 68 个站台通道。地铁 1、4、Q、7、A、L 线、两条通勤铁路和机场联络线共 9 条，均以废弃高架表现。站台可步行到达，列车为静态模型。

工程已打开时，启动器只切回原窗口。要更换机位，在 Main 停止游玩，按 [M04 机位说明](M04_仓库接入.md#旱城农场与南部旧盆地)运行 [open_nyc.py](Tools/M04/Warehouse/open_nyc.py)。按 G 显示或隐藏编辑器图标。

[晨光](Docs/Look/CitySunrise.png) · [黄昏](Docs/Look/CitySunset.png) · [夜间桥面](Docs/Look/CityNight.png) · [沙暴](Docs/Look/CityStorm.png)

以下为早期版本的场景和路线演示。当前光照和配色以 [视觉规范](agent.md) 中的实机图为准。

[UE 场景短片](ArtSource/Greyline/Preview/UE_Expedition.mp4) · [折光门](ArtSource/Greyline/Preview/UE_Main_Planet.png) · [方舟货舱](ArtSource/Greyline/Preview/UE_Main_Hold.png) · [晶簇陨坑](ArtSource/Greyline/Preview/UE_Main_Rift.png)

[仓库入口](ArtSource/Greyline/Preview/UE_Main_Approach.png) · [装卸前场](ArtSource/Greyline/Preview/UE_Main_Loading.png) · [登记台与实时库存](ArtSource/Greyline/Preview/UE_Main_Registration.png)

## M01：种植床与土壤

- `APlantBed`：床位编号、土壤肥力/水分/温度、辐射/毒素参数，可在 Details 面板逐实例调整。
- 土壤品质按肥力分为贫瘠、普通、肥沃；对应生长演示倍率分别为 0.5、1.0、1.5。`SetSoilFertility` 会限制输入范围并刷新品质。
- 每块床包含碰撞盒和种植点，外观使用 PolygonFarm 的 `SM_Prop_PlantBox_Large_01`。在床位 0 启用了可观察的生长进度演示；真正的作物生命周期留给后续模块。
- `Main` 地图有六块独立编号的种植床；地面已扩展以容纳全部床位。

## M03：作物与种子配置

Main 保留六块原有床位，床位 0、1 在运行时分别自动种植胡萝卜和卷心菜；其余床位可通过 Details 测试按钮种植。作物数据来自 `Content/0_/Data/Plants.csv` 和 `DT_Plants`，种植点显示幼苗、生长期、成熟期模型。水分、肥力、温度、辐射和毒素共同影响生长，生长过程消耗床位水分。

成熟作物整批入库后清空床位，拒收时保留作物。M04 已接入种子扣除和正式仓库；在床位 Details 中选择“收获至农场仓库”即可入账。M03 的测试接收器仍可单独验证交付回执。[M03 操作与交接说明](M03_交接说明.md)

## 验证

在 UE 编辑器中打开 `Main`，检查 `PlantBed_M01_00` 至 `PlantBed_M01_05` 的参数，然后运行 PIE。已使用 UE 5.8 构建 `AshFarmEditor`，并通过地图重新加载、品质/倍率边界测试及六块床 `BeginPlay` 的运行日志检查。

## 素材

`Content/PolygonFarm` 是项目使用的第三方美术素材。来源与署名见[项目首页](README.md#inside-the-project)，复用前请核对相应许可。
