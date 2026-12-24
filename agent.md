# 灰烬农场 · 视觉规范

在修改本项目的任何文件前，先读完本页。它适用于主地图、运行时生成内容、美术源文件、导入脚本、界面及宣传截图。只改逻辑时保留已有外观。修改视觉方向时，先在游戏里验证，再更新本页和对应的实机图。

## 旱城里的灰线农场

灰线是一座仍在运转的种子保全站。站在院子里，应当先看清作物、仓库入口和住宅工作灯，再看到布鲁克林的楼群、Q 线高架与星环。向南出城后，断桥、折光门和风蚀山脊才成为视线的重点。让玩家从磨旧的金属、修补过的棚布和有人照料的绿芽看出这里还能生活。

![从前场看灰线仓库、住宅、城市楼群和星环](Docs/Look/Forecourt.png)

| 视角 | 画面目标 | 实机基准 |
| --- | --- | --- |
| 清晨开局 | 长影划过地面，木框和土壤明度有别，幼苗保留绿色 | [种植床](Docs/Look/Farm.png) · [肩后](Docs/Look/Walk.png) |
| 徒步第一人称 | 右手握柄、左手托枪，袖口延伸到画框外。开镜后停用步伐起伏，横移时准星保持在瞄具通孔中心。交互时能看见目标和伸出的手，通知留在生命条上方 | [补给箱](Docs/Arsenal/Armory.png) · [持枪](Docs/Arsenal/Rifle.png) · [瞄准](Docs/Arsenal/Sight.png) · [装备](Docs/Arsenal/Kit.png) |
| 纽约街道 | 高架阴影中保留眼睛、肩部和头盔的轮廓。上方提示攻击方式，准星附近显示目标距离和剩余生命 | [撕咬](Docs/Streets/Walker.png) · [重击](Docs/Streets/Brute.png) |
| 田间主路蹲伏 | 徒步按住 Ctrl 后视线平稳降低，瞄准方向不变。肩后检查屈膝和鞋底接地，低顶下松开按键时保持蹲姿 | [站立](Docs/Streets/FirstStanding.png) · [蹲下](Docs/Streets/FirstCrouched.png) · [肩后](Docs/Streets/ShoulderCrouched.png) · [蹲走](Docs/Streets/CrouchWalk.png) |
| 南门货场 | 矮墙近侧显示翻越提示，动作中收起武器、双手伸到画面下方，落地后恢复持握 | [翻越提示](Docs/Streets/Approach.png) · [移动与街区测试](Docs/Streets/README.md) |
| 灰线生活区 | 从田埂看见 04 塔与管廊，从主院看见横向工作灯和住宅入口。夜间保留从城门到仓库的连续暖光 | [田埂](Docs/Streets/Lane.png) · [主院](Docs/Streets/Mill.png) · [日落](Docs/Streets/Afterglow.png) · [入夜](Docs/Streets/Lamps.png) · [南门夜景](Docs/Streets/Night.png) |
| 徒步晴天 | 灰蓝高空过渡到浅杏地平线，星环有纹理，桥墩后方的山脊逐层变浅 | [折光门](Docs/Look/Gate.png) |
| 农场清晨 | 楼群遮住低角度日光，工作灯照亮种植床，住宅轮廓和后排街道可辨 | [晨光](Docs/Look/Dawn.png) |
| 农场正午 | 屋顶和空地明亮，阴影缩到檐下，高架和楼群在星环下分出层次 | [正午](Docs/Look/Basin.png) · [仓库](Docs/Look/Court.png) · [住宅](Docs/Look/Living.png) |
| 农场黄昏 | 落日染暖城市天际线，楼影横过院子，背光面能看清门窗和路牌 | [落日](Docs/Look/Dusk.png) · [暮光](Docs/Look/Twilight.png) |
| 农场夜间 | 冷蓝月光照出道路和建筑轮廓，入口工作灯和星环清楚可辨 | [入夜](Docs/Look/Night.png) · [山谷月色](Docs/Look/Moon.png) |
| 逆光远眺 | 旧盆地的公路伸向尘雾，保留塔体轮廓与路边引导灯 | [旱谷](Docs/Look/Valley.png) |
| 沙暴 | 琥珀尘幕压低远处对比度，先隐去山脊，再弱化楼群，近处的路和门仍可辨 | [同机位沙暴](Docs/Look/Storm.png) |

### 灰线 04 指挥塔和基地

当前北端以[上古黑龙与四座尖塔](Docs/Farmstead/Onyx/README.md)为最高轮廓。深色翼膜与蓝钢鳞片要有明暗层次，眼光和背脊用冰蓝色，塔冠尖拱和铜色花窗位于双爪下方。[南门装甲](Docs/Farmstead/Onyx/Gate.png)用浅镍色面板、深色框架和小面积橙色标线，保持车道通畅。住宅上层用暖色竖窗。中轴井台已移除，取水点在水处理楼外，后续调整需复查井边的角色通路。

普通农庄的北端以[双斜撑和琥珀色种子筒](Docs/Farmstead/Bastion/Tower.png)定位。南门通往塔楼的中轴和六块田保留净空。外墙用浅色护板、深钢检修缝和橙色识别带，居住空间保留木作。进入[指挥室](Docs/Farmstead/Bastion/Tactical.png)后，青色仪表和橙色路线需要区分，侧梯、桌面和护栏要分层。对照[港区近景](Docs/Farmstead/Bastion/Relief.png)检查桥索与码头。[主楼正面](Docs/Farmstead/Onyx/Facade.png)保持净空，调整塔高后复测楼后档案室平台至指挥室北门的折返梯，检查环形检修廊是否穿出楼板。详见[基地实机记录](Docs/Farmstead/Bastion/README.md)。

## 纽约四区与干涸河谷

保留曼哈顿、布鲁克林、皇后区和布朗克斯。把谷底、街道和农场接成连续旱地，移除斯塔滕岛、自由岛及海港设施。曼哈顿保留金融区、中城和哈莱姆，高层轮廓沿干谷伸展。桥下铺风蚀冲积土和碎石，原沿岸仓场改作陆路救援仓。干燥荒地用枯枝、褪色布棚、露出地表的供水管和空垄沟表现，留给作物的绿色应当格外醒目。

![从布鲁克林高架旁看农场、灰线仓库和住宅](Docs/Look/FarmBlock.png)

农场占布鲁克林八个相邻街格。默认农庄从南门出发，沿西侧货运路向北，再沿北街向东可到 Q 线国王公路站西侧坡道。经典农庄可直接走北门或西门。沿高架向南经南场站和 04 BASIN 引道可到旧盆地。用[交通图与农场放大图](Docs/Look/NYC.svg)核对路线。

![从干谷上空看曼哈顿天际线和布鲁克林桥](Docs/Look/CitySunrise.png)

| 视角 | 画面目标 | 实机基准 |
| --- | --- | --- |
| 街区农场 | 温室骨架、旧垄沟和储水设施沿院外布置。门架让出步行带，能看到高架和两侧街廓 | [清晨](Docs/Look/FarmDawn.png) · [北门](Docs/Look/FarmStreet.png) · [南侧种植区](Docs/Look/FarmFields.png) · [院落](Docs/Look/FarmCourt.png) · [从 Q 线站台回望](Docs/Look/FarmPlatform.png) |
| 俯瞰 | 全景左侧为北，斜街贯穿曼哈顿网格，双机场有跑道，外围低层住宅与中城分开 | [四区](Docs/Look/CityPlan.png) · [中城](Docs/Look/CityMidtown.png) · [肯尼迪机场](Docs/Look/CityJFK.png) |
| 进城 | 旧路通向检疫站，高架从街道中间穿过，坡道、站台和废弃车厢能分辨 | [检疫站](Docs/Look/Approach.png) · [南口](Docs/Look/CityStreet.png) · [站台](Docs/Look/CityMetro.png) |
| 干谷 | 桥墩落到干谷底，废车避开通行带，隧道内能辨认边线 | [谷底](Docs/Look/CityGorge.png) · [远景](Docs/Look/CityDryValley.png) · [正午](Docs/Look/City.png) · [落日](Docs/Look/CitySunset.png) · [隧道](Docs/Look/CityTunnel.png) |
| 街区 | 保留破损楼层、锈蚀外梯、木板封窗与断电广告牌。荒草和疏林让开公园四向步道 | [住宅](Docs/Look/CityHomes.png) · [剧院](Docs/Look/CityTheatre.png) · [时代广场](Docs/Look/CityTimes.png) · [中央公园](Docs/Look/CityPark.png) |
| 布鲁克林桥 | 同机位检查悬索投影、撤离指示和车道净空。沙暴中近端桥塔仍可辨，夜间保留点状引导灯 | [晨光](Docs/Look/CityDawn.png) · [正午](Docs/Look/CityBridge.png) · [黄昏](Docs/Look/CityDusk.png) · [夜间](Docs/Look/CityNight.png) · [沙暴](Docs/Look/CityStorm.png) |

### 地标与受损街景

站在街道上先看出地标的轮廓，再看清缺窗、裂口和沉积物。楼高和街宽按游戏尺度压缩，外观以纽约建筑为原型。局部破损保留最有辨识度的轮廓。

| 机位 | 检查重点 | 实机基准 |
| --- | --- | --- |
| 帝国大厦 | 石灰石竖肋、多级退台、系泊桅杆与天线，黄昏要能读出各级退台 | [正午](Docs/Look/CityEmpire.png) · [黄昏](Docs/Look/CityEmpireDusk.png) |
| 克莱斯勒大厦 | 七层金属拱冠、放射状三角窗、鹰饰和尖顶，应与邻近的石质楼群拉开质感 | [塔冠](Docs/Look/CityChrysler.png) · [天际线](Docs/Look/CityTowers.png) |
| 世贸一号 | 基座以上三角玻璃面交替收分，保留斜接缝和细长天线 | [金融区](Docs/Look/CityTrade.png) |
| 熨斗大厦 | 两侧街墙收拢到圆角船首，保留窗带、横向线脚和挑檐 | [街角](Docs/Look/CityFlatiron.png) |
| 布鲁克林桥 | 双尖拱、四根主缆与密集斜拉索。中央桥柱下方架空，留出角色通道 | [石塔](Docs/Look/CityArch.png) |
| 步行 | 细裂纹、坑沿、剥落沥青、碎石和风积沙相互穿插，风沙横穿街道，不遮断行走视野 | [街面](Docs/Look/CityPavement.png) · [损毁街区](Docs/Look/CityScars.png) · [沙暴](Docs/Look/CityDust.png) |
| 战损路肩 | 露筋混凝土、碎砖和断梁沿路缘堆积。用翻折的引擎盖、缺失的车门和撕开的货斗区分车壳与可驾驶车辆。给路口、入户通道和车门留出空间 | [砖堆](Docs/Rover/Aftermath/Rubble1Day.png) · [废车](Docs/Rover/Aftermath/Wreck3Day.png) · [皮卡](Docs/Rover/Aftermath/Wreck4Dusk.png) |
| 夜间 | 时代广场灯牌、零散窗灯和部分路灯间歇失电。隧道保留稳定灯列，检查光源和照亮的路面同步明暗 | [时代广场](Docs/Look/CityNeon.png) · [故障灯实录](Docs/Look/CityPower.mp4) |

[街面风化](Tools/M04/Warehouse/ny_erosion.py) 与[风沙](Tools/M04/Warehouse/ny_wind.py) 单独成组，不承担路面碰撞。前者在通行带内只绘制平面痕迹，后者利用顶点密度、两层运动纹理和深度渐隐。晴天由农场进入市区后，近地雾偏向浅赭色，夜间浮尘减弱，沙暴时加强。暖白、青色、琥珀色三组灯使用不同周期，灯管材质和对应的灯光函数共用时间曲线。农场工作灯和室内灯不接故障线路。

### 住宅街巷与院落

从高处先辨认主路，再看支路怎样绕过住宅、接入丁字口或收进院落。保留高架下的通道、桥隧出入口和曼哈顿核心区的轴线。住宅区用长弯、反向弯和圆角转向打断重复的十字路口。相连的院子共用风积土和碎石地面。枯树、断墙与旧围栏避开入户小径，原来的分界线上不应出现旧路缘、灯杆或残留标线。沿街走时，房屋前后错开，入口小径通向临街的人行道。

![布鲁克林的弯道、丁字口和连片院落](Docs/Look/CityBrooklynBends.png)

[皇后区的连续转向](Docs/Look/CityQueensLanes.png) · [哈莱姆街角](Docs/Look/CityHarlemTurn.png) · [布朗克斯支路](Docs/Look/CityBronxLane.png) · [院落](Docs/Look/CityYards.png) · [街面](Docs/Look/CityBendStreet.png) · [同机位夜景](Docs/Look/CityLaneNight.png)

用[街巷中心线](Tools/M04/Warehouse/ny_lanes.py)和[住宅选址](Tools/M04/Warehouse/ny_frontage.py)复查布局。俯视时要避免相邻四块住宅被横平竖直的街道围成连续田字格。按实际弯道检查门前通路、路灯、废车、风沙和坡道净空。沿街转向后，室内陈设、灯位、招牌和近景墙面仍需与楼体对齐。

### 居民区轮廓与全毁地块

沿街看过去，同一小区可以共享檐口、墙面色调和屋面做法，双栋地块的两楼要有不同轮廓。布鲁克林让错层、退台和锯齿顶交替，皇后区保留低矮的双坡、四坡和折坡屋。哈莱姆用坡屋阁楼和切角处理街口，布朗克斯以开口内院、侧翼和高低双楼留出空隙。老街保留首层招牌与外梯，上部随街区变化。

![布鲁克林街区的错层住宅、退台和坍塌地块](Docs/Look/CityBrooklynRoofs.png)

| 机位 | 画面目标 | 实机基准 |
| --- | --- | --- |
| 低层与高层 | 从街口分辨坡顶、老虎窗和高低错落的楼翼。内院凹口能看见侧窗与阴影 | [皇后区](Docs/Look/CityQueensRoofs.png) · [哈莱姆](Docs/Look/CityHarlemRoofs.png) · [布朗克斯](Docs/Look/CityBronxCourts.png) |
| 全毁住宅 | 只剩残墙、倒伏楼板、钢筋和碎砖，轮廓明显低于邻楼。夜间原房间没有工作灯，邻楼入口仍可辨 | [街边](Docs/Look/CityRuin.png) · [连片坍塌](Docs/Look/CityRuinBlock.png) · [同机位夜景](Docs/Look/CityRuinNight.png) |

[住宅清单](Tools/M04/Warehouse/ny_housing.py)按栋数分配约五分之一全毁。当前 1,166 栋住宅中有 233 栋全毁，保留 63 栋老街住宅和十套巡览房间。办公塔楼、地标、公共设施和农庄不计入。全毁地块仅生成[瓦砾和断墙](Tools/M04/Warehouse/ny_ruins.py)，移除相应门位、室内陈设、灯光和窗带。修改清单后同步更新街区、近景、室内痕迹、灯位、[交通图](Docs/Look/NYC.svg)和[净空报告](ArtSource/Greyline/Checks/ny_clearance.json)。

### 战后建筑与室内

街边保留应急灯、配电箱和标牌，透过破窗可以看到店铺或住处。用卷曲的金属帘、剥落墙面、外露钢筋和烧蚀的电缆表现未来战争留下的冲击。风沙从门缝吹进房间，碎石和断裂地砖顺着破口分布。首层保留可走的入口和通道，高层用受损窗带和残墙维持天际线。步行检查时从街面穿过门槛，走到工位，再回头看出口。

![从街边透过受损外墙看到室内](Docs/Look/CityEntrance.png)

多层建筑在 Main 游玩时加载上层。沿街住宅从门外能看见[楼梯入口](Docs/Storeys/Entrance.png)，上行看清踏步铜边和转向，下行看清[顶层护栏和梯井](Docs/Storeys/TopLanding.png)。大厦在门内以[蓝色灯柱](Docs/Storeys/LiftEntrance.png)和黄黑踏板标出电梯，检查[楼层面板](Docs/Storeys/LiftPanel.png)的当前层和首层、顶层按钮。到站时视线朝走廊，两侧留出绕行空间。按[实机路线](Docs/Storeys/README.md)复查楼层进出、房间照明、门牌与家具。上层沿用本页材质和破损程度，保持街上看到的退台与天际线。

从街对面先辨认招牌，再看墙面裂纹、窗框、外挂冷凝机和变形的阳台栏杆。每跨窗格对齐原有窗间墙，保留受损窗、断电窗和零星亮窗的差别。靠近门边能看到铆钉、褪色的门牌和民防告示。室内让工位保留最亮的局部，后间的床铺、墙报和走线在暗处仍有轮廓。

街屋按栋随机分配[十二种旧墙面](Docs/Wallcoverings/index.html)，同一栋的窗间墙和转角材质要连续，相邻楼栋尽量错开。剥落漆面、灰泥、锈铁皮、风化木板和外露钢筋都保留积灰。固定种子 423 让重新进城后外观稳定。移动街屋时按[材质和地块清单](ArtSource/Greyline/Wallcoverings/README.md)重建分配图。用[清晨](Docs/Wallcoverings/NorthDawn.png)、[正午](Docs/Wallcoverings/NorthCorner.png)和[黄昏](Docs/Wallcoverings/NorthSunset.png)的同机位检查背光面细节和招牌对比度。

完整玻璃保留积尘、透光和反射。让开窗洞，避免设备盖板和告示板挡住瞄准点。射击只击碎命中的窗格，邻格和框架保持原样。对照[住宅](Docs/Wallcoverings/HouseIntact.png)、[命中瞬间](Docs/Wallcoverings/HouseImpact.png)和[碎片落下后](Docs/Wallcoverings/HouseBroken.png)。改动窗框布局后用 [ny_glazing.py](Tools/M04/Warehouse/ny_glazing.py) 重建城市与仓库的 `Windows.bin`，农庄在运行时登记。用 [Wallcoverings](Tools/M04/Warehouse/verify_wallpapers.py) 和 [Glazing](Tools/M04/Warehouse/verify_glazing.py) 在 Main 复查墙面、窗格和街区返回后的破损状态。

| 机位 | 画面目标 | 实机基准 |
| --- | --- | --- |
| 街屋立面 | 相邻楼栋可辨认出不同表面，门牌、招牌文字朝向正确，窗框与阳台不遮住入口 | [整排店面](Docs/Wallcoverings/CityShopRow.png) · [门边对讲机](Docs/Look/CityDoorbell.png) · [上层窗带](Docs/Wallcoverings/CityUpperWindows.png) |
| 街屋夜景 | 从街上能找得到门，室内能分清前后铺位和两盏工作灯 | [街边](Docs/Wallcoverings/CityShopNight.png) · [宿舍](Docs/Look/CityHomeNight.png) |
| 街屋上层 | 数字门牌与楼层一致，起居区保留暖色木作，育苗架和叶片在冷光下分层 | [二层门牌](Docs/Storeys/SecondLeft.png) · [休息室](Docs/Storeys/SecondLounge.png) · [四层育苗间](Docs/Storeys/TopRoom.png) |
| 大厦和公共设施上层 | 办公桌、床头设备和讲台形成不同的视觉中心，桌椅避开门口和电梯回程 | [办公楼](Docs/Storeys/OfficeRoom.png) · [病房](Docs/Storeys/HospitalRoom.png) · [教室](Docs/Storeys/SchoolRoom.png) |
| 普通街屋 | 门头与室内用途相符，铺位、货架、修理台避开中央通道。冷暖灯指引工作区和后间 | [洗衣铺](Docs/Look/CityLaundry.png) · [杂货铺](Docs/Look/CityMarket.png) · [药房](Docs/Look/CityPharmacy.png) · [无线电](Docs/Look/CityRadio.png) · [食堂](Docs/Look/CityKitchen.png) |
| 住所与补给 | 床架、书本、旧屏幕、幼苗和水表按人物尺度布置，留出磨损和使用痕迹 | [旧书室](Docs/Look/CityLibrary.png) · [宿舍](Docs/Look/CityDorm.png) · [休息厅](Docs/Look/CityLounge.png) · [育苗间](Docs/Look/CitySeedlings.png) · [净水站](Docs/Look/CityPurifier.png) |
| 曼哈顿地标 | 撤离厅的铜质罗盘、检修车、通信中继环、印刷机与演播室镜头各自形成视觉中心。入夜仍能辨明出口和设施 | [帝国](Docs/Look/CityEmpireHall.png) · [夜间](Docs/Look/CityHallNight.png) · [克莱斯勒](Docs/Look/CityChryslerHall.png) · [世贸](Docs/Look/CityTradeHall.png) · [熨斗](Docs/Look/CityFlatironHall.png) · [时代广场](Docs/Look/CityStudio.png) |
| 公共设施 | 沿地面导向线和灯列可以辨认舞台、病床、窗口和柜台 | [剧院](Docs/Look/CityAuditorium.png) · [急诊](Docs/Look/CityTriage.png) · [车站](Docs/Look/CityConcourse.png) · [市政厅](Docs/Look/CityCouncil.png) · [航站楼](Docs/Look/CityTerminal.png) |
| 营地与旧盆地 | 岗亭坡道转角和粮仓门槛留出净空。新建避难屋的四个角舱之间可双向通行 | [营地](Docs/Look/CityCamp.png) · [岗亭](Docs/Look/CityLookout.png) · [粮仓](Docs/Look/GrainRefuge.png) · [避难屋](Docs/Look/FieldShelter.png) |

[十套普通内饰](Tools/M04/Warehouse/ny_rooms.py)按建筑坐标固定随机分配，保留原有店铺标识。[地标](Tools/M04/Warehouse/ny_grand_halls.py)和[公共设施](Tools/M04/Warehouse/ny_civic_rooms.py)单独布置。门位、照明和通行路线共用 [ny_access.py](Tools/M04/Warehouse/ny_access.py) 的数据。重新布置时同步生成 `NY_Erosion` 的室内痕迹。近距离工作灯随距离淡出，远景依靠窗内自发光和街道灯列。用[建筑巡览](查看建筑内饰.cmd)在第一人称下复查室内，用 [verify_shelter.py](Tools/M04/Warehouse/verify_shelter.py) 单独检查建成的避难屋。

[近景细节](Tools/M04/Warehouse/ny_architecture.py)分成 35 个 `NY_Fit_*` 网格，按距离隐藏，保留原楼体的碰撞和阴影。调整地块、门窗或室内工位时，按[近距离建筑细节](M04_仓库接入.md#近距离建筑细节)同步重建。标识与远景窗带贴图由 [ny_surface_maps.py](Tools/M04/Warehouse/ny_surface_maps.py) 生成，街屋墙面使用[分配图](Tools/M04/Warehouse/wall_layout.py)选择材质层。

### 地图与通行检查

进城引道沿用 Starport 资产名。主城以 [ny_plan.py](Tools/M04/Warehouse/ny_plan.py) 的米制坐标布置，由 `world` 把农场定位到世界原点，UE 使用厘米并交换 XY。农场保留原地形中央边长 72 米的方形地块，周围由 [ny_farm.py](Tools/M04/Warehouse/ny_farm.py) 接入街道，外圈和干谷由 [ny_desert.py](Tools/M04/Warehouse/ny_desert.py) 生成。旧盆地资产和灯具、行走路径与外围栖地用 `basin_world` 统一平移。星球和环带绕农场原点等比放大四倍，保持农场视角下的大小，避免与城市高层相交。两条隧道的工作灯由 `install_site_lights` 沿洞壁布置。

调整建筑或交通线后运行 [铁路检查](Tools/M04/Warehouse/ny_transit.py) 和 [源模型净空检查](Tools/M04/Warehouse/ny_clearance.py)，用 [交通图生成器](Tools/M04/Warehouse/ny_atlas.py) 更新图。用 [栖地生成器](Tools/Fauna/ranges.py) 复查引道两侧的动物与鸟群。导入后运行 [UE 碰撞检查](Tools/M04/Warehouse/verify_expedition.py)，覆盖公路桥、隧道、站台和农场出口，再用 [角色移动检查](Tools/M04/Warehouse/verify_travel.py) 抽查真实行走。

## 配色与材质

以下场景色是 sRGB 观感参考。材质贴图保留自身色差和明暗，避免把屏幕取色直接当作 UE 线性光照参数。

| 用途 | 颜色 | 用法 |
| --- | --- | --- |
| 砂岩与积尘 | 浅沙 `#D7BB95`、红土 `#A3694D`、岩褐 `#715044` | 大面积低饱和暖中间色，沿空地、车辙、岩壁做尺度变化 |
| 建筑与设备 | 骨白 `#D5C6AC`、氧化铁 `#884D35`、炭灰 `#363236` | 受光边缘偏暖，凹槽、管线和檐下保留冷灰暗部 |
| 天空与远景 | 灰蓝 `#91AEC5`、尘杏 `#E8C7A1` | 高空留冷色，低空偏暖。远物逐层降低饱和度和反差 |
| 功能点缀 | 琥珀 `#F2B361`、水蓝 `#93CADA`、叶绿 `#B5D198` | 路灯与引导、供水与仪表、作物与健康。晶簇和折光门可局部保留冷色发光 |

- **地面**沿用 `M_alluvium` 的两层土石纹理。顶点 R 控制碎石混合，G 控制明暗。保留粗糙度和法线细节，逆光下避免出现连续白亮的湿面。
- **建筑**优先使用低矮厚墙、圆筒、仓体、外露管线、遮阳布、天线和垂落电缆。让钢件、织物和混凝土的粗糙度有区别。积灰集中在朝上表面和接缝，磨损集中在踏步、门沿和手常触及的位置。
- **光照**清晨和傍晚用低角度暖光，正午提高太阳，入夜由冷色月光接替。靠灰蓝天光托起阴影，靠距离雾分开前、中、远景。室内用门窗入光和局部暖灯标出登记台、床头、收货口。避免全屏橙色滤镜、纯黑阴影、大面积霓虹和强泛光。
- **天体**保留实际星球、倾斜环带和模型遮挡。白天暗面融入周围天空，夜间仍能看到环纹。不要将参考图、水印或文字烘进天空。

Main 中保存的主光朝向为俯角 16°、偏航 33°，对应 06:00 开局。晴天正午主光俯角 58°、偏航 114°、强度 6.8、色温 5200 K，天光强度 1.15。18:00 主光降回 16°，偏航转到 195°。午夜月亮仰角 42°。正午高度雾密度 0.065，起始距离 1450 cm。后处理固定曝光范围为 0 EV100，补偿 +0.18，全局饱和度 0.82，泛光强度 0.14。

## 旧盆地 · 外域雕像与三座遗迹

![从北侧看到外域雕像、星冠与托星手](Docs/Caldera/Ring/Approach.png)

旧盆地延续灰线的工业材质与日夜变化。中央外域雕像朝北，以镂空星冠、托星手和身后星环引导远处视线。雕像下方的[拱廊](Docs/Caldera/Ring/RegentArch.png)保持四向通行。半径 76.2 米的石道在公路和原有构筑物处留空，三座首领地标距雕像中心均约 195.83 米。西北圣所以尖拱和飞扶壁承托巨型净化装置，远看是一轮碎裂的日冕。东南方向保留晶坑与裸岩。

| 检查位置 | 需要看清的内容 | Main 实机 |
|---|---|---|
| 北侧踏勘径与西北圣所 | `FarmBasin` 看清星冠和托星手，`FarmTide 12` 面向圣所北门，两闸之间保留通道 | [北望点](Docs/Caldera/Ring/Approach.png) · [圣所](Docs/Caldera/Ring/Corona.png) |
| 外围废都 | 视线顺着拱道延伸到断跨。残卷装置应落在可走的坡面上 | [西廊](Docs/Caldera/West.png) · [东殿](Docs/Caldera/East.png) |
| 净水与供能 | 关闭时能认出圆锁，门内两侧有设备，手轮前保持站位 | [升降闸](Docs/Caldera/Closed0.png) · [净水间](Docs/Caldera/Room0.png) |
| 圣所内部 | 守望者的眼与翼有清楚的轮廓。橙圈提示闪避，青圈提示反击，同步显示文字和时间 | [守望者](Docs/Caldera/Warden.png) · [反击](Docs/Caldera/Ward.png) |

建筑由 [Caldera 生成脚本](Tools/Caldera/) 维护，在 Main 开始游玩后生成。更新后按[远征说明](Docs/Caldera/README.md)运行实机测试，保留四个方向的步行通路、原勘测线和野生聚落。不要在关卡里额外放置同一组建筑。

### 生态入侵

站在盆底，日冕、东北的铜穹观测宫和西南的螺旋高炉应当有三种清晰的剪影。地表菌脉以深靛色、暗青色为主，珊瑚色流光向城移动。越靠近布鲁克林，寄生体越小。保留旧道路和裸露的岩面，以便从地面辨认方向。压制孢巢后，该区的流光熄灭，石造物与枯死外壳保留碰撞。

| 观察点 | Main 实机检查 |
|---|---|
| 盆地两翼 | [观测宫](Docs/Caldera/Dome.png) · [螺旋高炉](Docs/Caldera/Spire.png) · [南碑巨花](Docs/Caldera/South.png) |
| 迁飞走廊 | [成幼混群](Docs/Caldera/Migration.png) · [04 桥拱](Docs/Caldera/Bridge.png) · [布鲁克林桥头](Docs/Caldera/Fingers.png) |
| 环境响应 | [孢巢](Docs/Caldera/Nest.png) · [收缩后](Docs/Caldera/Husk.png) · [回迁后](Docs/Caldera/Retreat.png) |

### 三座祭台与街区

按[实测布局](Docs/Caldera/Plan.svg)核对环心与三座遗迹的视线。西、东、南三段水道保持七跨，中央断开，后排五栋街屋入口对准拱洞。[高处俯看](Docs/Caldera/Ring/RingPlan.png)应能找到三座地标，[外环](Docs/Caldera/Crescent.png)应能看出拱道的走向。保留两侧南北通坡和可供跑跳的圆台。移动圣所时同步更新 CalderaLayout.h、工位与巡线生成表、预览坐标和验证脚本。东西残卷、菌脉、雕像和其他领地沿用盆地原点。

在 Main 开发控制台中用 `FarmTide 4` 查验[窥星母鳐](Docs/Caldera/Oracle.png)和三处[观测盘](Docs/Caldera/Refraction.png)，用 `FarmTide 5` 查验[熔脊铸王](Docs/Caldera/Foundry.png)的[举螯预警](Docs/Caldera/Hammer.png)。离开圆台只重置当前战斗。检查领奖与孢巢的状态，确保两翼独立且不阻塞主殿。

检查材质与照明时打开[实机对比](Docs/Caldera/Compare.html)。在水闸前检查铆件、压力表、手轮和门框磨损，在[外环水道](Docs/Caldera/Waterway.png)检查房屋入口与拱脚，俯瞰时检查地标在扬沙中能否分开。Caldera 独立材质只应用在该目录内。重导局部模型后要运行 `import_surfaces.py` 恢复材质槽。

### 领地地表和巡哨

参考[局部平面图](Docs/Caldera/Territories.svg)核对六座建筑和巡线。每次移动工位后核对 `TerritoryStations.inl` 与 `ArtSource/Caldera/Territories/layout.json`。以原地形采样为基准，检查[圣所干渠](Docs/Caldera/DeltaBanks.png)、[矿晶脊](Docs/Caldera/PrismRidge.png)、[熔岩堤](Docs/Caldera/SlagFields.png)与道路、旧有动物栖地的过渡。确认[巡灯蛾](Docs/Caldera/Guard0.png)、[棱镜水母](Docs/Caldera/Guard1.png)、[焰翼蝠](Docs/Caldera/Guard2.png)的巡线与附属建筑错开。工坊增益、巡哨召回与首领封存状态应分别验证。

[实机踏勘](Docs/Caldera/Fieldbook.html)按 0 查看环心，按 1、2、3 切换早期领地，用方向键逐一查看八类机位。变更资源加载、远距离动作更新或天气后，可按[帧时间对照](Docs/Caldera/FrameTimes.md)重跑农场、城区、04 引道与旧盆地两圈。保留原始帧间隔，检查重复经过引道时是否还有长帧。

## 南门夜防、巡护员和车队

- [南门](Docs/NightWatch/Midnight.png)的对射灯只照出三路来敌的轮廓。冷暖各照向对面街口，避免最近一排的衣料过曝。保留中间的运输车通道。近景核对[混合队形](Docs/NightWatch/Front.png)，远景核对防守与收枪之后的门体状态。
- [灰线巡护机器人](Docs/NightWatch/Face.png)保留初版 Manny 的象牙白面甲、颈部装甲与机械手，穿灰蓝夹克、红褐围巾、工装裤和绑带靴。按 K 切换[双滤芯半面具](Docs/NightWatch/Mask.png)，检查侧面绑带与下颌净空。核对[背部斜挎带](Docs/NightWatch/Back.png)和 [J7](Docs/NightWatch/Flight.png)的安装位置。第一人称与 VR 共用白色护片、黑色关节的机械手套。骑乘时共用角色外观，进入驾驶视角隐藏骑手。造型和来源见[角色源文件](ArtSource/Survivor/README.md)。
- [盘塔巨蛇](Docs/NightWatch/Fieldbook.html#spire-viper)盘绕曼哈顿帝国大厦。塔楼本体保留原模型。若更改纽约街区或地标，复核 [Spire Viper](Tools/CitySiege/SpireViper.md) 中的塔基坐标和退台高度。运行 Serpent 场景核对街面锁定、横移闪避、毒液残留、持续伤害和反击。
- [四车昼暮对比](Docs/NightWatch/Fieldbook.html#motor-pool)使用原场景光。检查车轮接地、驾驶舱玻璃透光、双风扇投影与坦克履带的左右差速。更改车身造型后在 Main 复测上下车、转向和炮口视线。
- 06 号车的[车尾](Docs/Rover/MotorPool/TruckRearDay.png)和[驾驶舱](Docs/Rover/MotorPool/TruckCab.png)采用分段护板、货物绑带与低矮的双表盘。车速使用原 HUD 的实时读数，指针为装饰。
- 城市中继楼使用两种人形巨兽。[地面型](Docs/NightWatch/GroundPortrait.png)借助长臂和脚掌表现挥拳时的蓄力，[空中型](Docs/NightWatch/AirPortrait.png)用翼膜与胸核表现雷击方向。按 [CitySiege](Tools/CitySiege/README.md) 复测预警、分层破坏与修复。
- 在 Main 同一街口核对[各类感染者的固定血色](Docs/Arsenal/HitColors.png)，再从[侧面](Docs/Arsenal/HitProfile.png)检查血滴沿弹道从目标背面喷出。玩家[受伤红闪](Docs/Arsenal/Damage.png)时仍须看清准星。肩后检查[倒地姿势](Docs/Arsenal/DownedPose.png)和返场站姿，第一人称检查[视野收暗与倒计时](Docs/Arsenal/Down.png)。VR 保留头部追踪。

## 终端与交互

复用 [FarmTerminal.cpp](Source/AshFarm/Private/FarmTerminal.cpp) 中的 `Greyline` 色板。面板 `Ink #111C1CF9`，普通按钮 `Umber #2C403E`，凹入行 `Recess #1D2C2C`，正文 `Cream #F4EAD3`，次级信息 `Mist #AFC3BA`。琥珀选中态配深字，危险保留红色。状态同时使用文字、图标或进度长度表达。

[主界面图册](Docs/NightWatch/Fieldbook.html#field-ledger)记录了粮仓、巡护机器人臂章和站内物资簿共用的麦穗纹样。手绘标记集中在 [FieldLedger.h](Source/AshFarm/Private/FieldLedger.h)，第一人称剪影和 HUD 在 [GreylineFieldPlate.h](Source/AshFarm/Private/GreylineFieldPlate.h)。选择水井或种植床时保留中央视野，探索时收起经营菜单。

[随身背包](Docs/Arsenal/Kit.png)和[手柄面板](Docs/VR/Backpack.png)复用 [FieldPack](Source/AshFarm/Private/FieldPack.cpp)。左侧两个武器槽和建造材料数量常驻，右侧用图标、名称和件数区分饮食、收成和补给。点选武器槽时在右侧[更换装备](Docs/Arsenal/Assign.png)。仓库用独立的 Stock 页。拿取食物或[田里的收成](Docs/Arsenal/HarvestInHand.png)后检查右手持物、收枪及吃喝和收纳提示。

保持标牌和交互反馈在强光与夜景里都能读清。新增模型避开种植床、道路、视线射线和第一人称入口。保留仓库编号、灯具开关、角色净空及动物识别色。

## 修改和复查

Quest 3S 的日常实机测试默认使用[独立版 APK](Docs/VR/README.md#standalone-quest-3s)。通过 USB 调试覆盖安装，沿用原签名并保留存档。启动头显应用库「未知来源」中的 **Ash Farm**，在本次启动日志中确认 `AshFarm Quest standalone active`，再检查手柄、驾驶和飞行。需要测试电脑渲染时可另用 [PCVR](Docs/VR/README.md#pcvr-launch)。

进入 Main 后先核对[农庄总图](Docs/Planning/Main.svg)。默认农庄的六块田在主路两侧，运输车朝南停在南门内。[住所](Docs/Farmstead/Lodge/README.md)和研究室入口要留出步行空间。带 `-ClassicFarm` 启动时保留北门车位。地图静态视口只显示开局前的场景。改变建筑覆盖范围后，同时复查动物路径、研究室样本点和运输车上下车空间。

跨分支联调可在独立渲染编辑器打开 Main，停止 Play，再执行 [Tools/Integration/verify_main.py](Tools/Integration/verify_main.py)。脚本为各模块单独启动临时游戏，默认输出到 `Saved/Integration`。用 `ASHFARM_INTEGRATION_SUITES=Ledger,Survivor,Serpent,CitySiege,MotorPool,VehicleFire,Rover,Farmstead,Lodge,SeedLab,Caldera,Fauna,City` 按需选择模块。查看 `checks.json` 和各模块的 `main-pie.json` 判断是否通过。

1. 默认地图为 `/Game/0_/Maps/Main`。环境参数和材质节点由 [import_station.py](Tools/M04/Warehouse/import_station.py) 的 `tune_light`、`make_material` 维护。改动这些参数时同步保存地图或对应材质资产，确保重新生成后画面一致。正常打开项目无需重导。
2. [FarmSeason.cpp](Source/AshFarm/Private/FarmSeason.cpp) 的 `InitializeLighting()` 读取地图基准值并在游戏中创建月光。`Lighting()` 按农场时钟驱动日月、天光、大气和雾。保留可移动的太阳和实时捕获天光、雾体的 `GreylineDust` 标签。天空大气分别以索引 0 和 1 绘制日月，游戏中隐藏只绘制太阳的模板天空球。沙暴时雾密度为正午的 5 倍。酸雨与辐射分别带轻微灰绿和灰紫色偏，灾害结束后按当前时刻恢复，避免累乘。
3. 需要重建时使用独立的 UE 5.8 编辑器进程，启用 `PythonScriptPlugin` 和 `EditorScriptingUtilities`。仅调环境时，给该进程设置 `ASHFARM_LOOK_ONLY=1` 后执行 `import_station.py`。它会保存 Main、`M_alluvium`、`M_sidereal`。未设置该变量时脚本默认执行整站导入。避免在另一个编辑器有未保存改动时覆盖资产。
4. 用渲染模式打开 Main，停止 PIE 后在 UE Python 控制台执行下方命令。脚本临时启动一局，在 `Saved/Look/` 写入 100 张截图和 `main-pie.json`。对照同一机位的清晨、正午、黄昏、暮光和夜间，检查种植床、折光门、仓库、住宅、纽约四区、逆光地面、沙暴和月亮。城市另有跨谷桥、站台、隧道、机场、天际线和街区机位。用 [ny_views.py](Tools/M04/Warehouse/ny_views.py) 中的居民区、街面与室内机位核对楼体、门窗、照明和战损。报告记录各机位的时刻、日月角度和强度，检查分块、时钟、暂停、倍速、视角和跨日雾效恢复。颜色和可读性仍需看图。

```python
import unreal
from pathlib import Path
root = Path(unreal.Paths.convert_relative_path_to_full(unreal.Paths.project_dir()))
exec((root / "Tools/M04/Warehouse/verify_look.py").read_text(encoding="utf-8"))
```

按实际改动补查 `V` 徒步、`G` 第一人称、持枪左键射击、右键单击切镜、`E` 交互、`F` 上下车、`G` 切换驾驶舱视角、`B` 开关随身背包、`I` 预览避难屋和终端悬停、选中、告警状态。用 [Arsenal 实机检查](Tools/Arsenal/verify_main.py) 检查开箱、开镜、换弹、治疗和返场。切换载具、飞行和装备面板时核对武器收起、双手平衡动作与输入恢复。交接时写明验证过的场景，区分实机结果与尚未验证的部分。

南门矮墙和生活区用 [Traversal](Tools/Traversal/verify_main.py) 检查跳跃、翻越、手部动作和日夜交替。日月同时发光时，强度较高的一方优先影响玻璃、水面和体积雾，日月在天空中的索引仍为 0、1。用 [Infected](Tools/Infected/verify_main.py) 检查城区敌人、掩体和受击预警。

## 巡航与夜防

[五挡侧拍](Docs/Survival/Main/Gear5.png)中，头部望向前方，脚踝随髋部后掠，喷口跟随背后的安装点。换动作后检查手脚 IK 和角色驱动骨架的轨迹，再看 [Flight](Tools/Survivor/verify_flight.py) 的实际侧拍。高速转弯时胶囊保持直立。

南北门使用现有门楼的门洞，门缝开启时要能看见道路。[南门](Docs/Survival/Main/SouthGate.png)与[日间追兵](Docs/Survival/Main/Intruder.png)分别用于复核关闭与通行。南墙装甲上沿比内侧碰撞墙高，改造门楼后同时检查墙脚、顶盖和落点。
