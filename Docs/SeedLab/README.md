# 灰线农场 · 遗种研究室

在主地图 Main 进入游戏后，沿农田主路向南走。红色横带和玻璃棚标出了研究室入口。开局的土豆、玉米和红甜菜都可以直接照料和收获。想自己再种这些品种，需要先找回对应的样本。

![研究室实机](Facade.png)

## 从样本到种子

1. 走近样本箱，用右手柄指向箱子并扣右扳机，选择 **Collect sample**。电脑端可按 **G** 进入第一人称，瞄准箱子按 **E**。样本按本局研究进度记录，不占背包和仓库空间。
2. 到研究室门右侧的投递窗或室内鉴定台登记样本。门内左边的亮屏是鉴定台，清理台上可以看到已登记的样本罐。
3. 在鉴定台完成鉴定，仓库会收到 **3 粒种子**。仓库剩余容量不足时，样本会保留。清出三格再来即可。该品种的仓库种子用完后，回到鉴定台可补领 **1 粒**。
4. 选择空田，在 **Lab seeds** 中选已鉴定的品种，或在电脑端派工人播种。每块田消耗 1 粒种子，刚播种和长到一半时各用 1 瓶背包里的水。错过浇水时间只会暂停生长，补水后继续。
5. 成熟后靠近田地，瞄准作物扣右扳机。整批收成会拿到手里。按 **A** 吃一份，按 **B** 收起剩余部分。电脑端依次用 **E** 收获、**1** 食用、**2** 收进背包。

| 样本位置 | 品种 | 每块田产量 | 普通田生长时间 | 温室生长时间 |
| --- | --- | ---: | ---: | ---: |
| A 南侧蓄水罐旁 | 土豆 | 3 | 75 秒 | 60 秒 |
| B 北门货棚前 | 玉米 | 4 | 120 秒 | 96 秒 |
| C 东北高架坡道下 | 红甜菜 | 3 | 100 秒 | 80 秒 |

表中时间按 1 倍速计算，缺水等待时间另计。详见[农田浇水和收获](../Farmstead/README.md)与[全部物资](../Supplies.md)。新一局会清空研究进度。

![室内实机](Recovered.png)
![容量不足提示](Archive.png)
![夜间实机](Night.png)

## 维护与验证

- [SeedLab.cpp](../../Source/AshFarm/Private/SeedLab.cpp) 管理三份样本的进度和种子补领。[作物表](../../Content/0_/Data/Plants.csv) 记录生长时间和收获数量。
- 修改作物表后，在编辑器 Python 环境执行 [import_tables.py](../../Tools/SeedLab/import_tables.py)，重新导入植物表。
- 编译 AshFarmEditor Win64 Development，打开 Main，停止 PIE，在 UE Python 控制台执行以下脚本。测试会开启独立 PIE，结果在 Saved/SeedLab。

```python
import unreal
from pathlib import Path
root = Path(unreal.Paths.convert_relative_path_to_full(unreal.Paths.project_dir()))
exec((root / "Tools/SeedLab/verify.py").read_text(encoding="utf-8"))
```

[研究室测试](../../Tools/SeedLab/verify.py)用第一人称交互和终端按钮检查三份样本、仓库容量不足、重复领取、播种、分两次浇水、收获到手、收进背包和种子补领。脚本在临时游戏里快进生长时间，并用角色移动输入检查门口坡道。田间缺水和物品占手时的处理由[浇水测试](../../Tools/Farmstead/verify_watering.py)单独检查。
