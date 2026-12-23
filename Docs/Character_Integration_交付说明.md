# Character Integrated 角色整合说明

> 当前主角为身穿野外工装的[灰线巡护机器人](../ArtSource/Survivor/README.md)，沿用 89 骨骼动画。下文关于 Astronaut、SWAT 与旧骨架的说明是早期整合记录。

基线是 Gitee 最新 `master` 提交 `ecd2cee179483ca1027632f2cb93a6127e79d7e9`。本分支 `codex/character-integrated` 在该主线基础上保留 GameFork 战斗纵切片，并加入两个已确认授权的人物外观。

## 人物候选与授权

- Astronaut：Quaternius，Poly Pizza 页面 [Astronaut](https://poly.pizza/m/3hC2i0CTuO)，Public Domain / CC0 1.0。
- SWAT：Quaternius，Poly Pizza 页面 [SWAT](https://poly.pizza/m/Btfn3G5Xv4)，Public Domain / CC0 1.0。
- 原始 glb、转换后的 FBX 和来源记录在 `ArtSource/Characters/`。
- 没有使用 Helldivers 提取模型，也没有将商业 IP 资产混入项目。

## UE 接入

- 两个人物都以带完整 62 骨骼的 SkeletalMesh 导入到 `/Game/0_/Characters/`。
- 导入时指定项目已有 `SK_Mannequin` 骨架，复用现有 Manny/Quinn 的 Rifle/Pistol 动画体系。
- `UCharacterAppearanceComponent` 默认显示 Astronaut，并隐藏原始 Manny 外观。
- 开发控制台命令 `FarmCharacter Astronaut` / `FarmCharacter SWAT` 可切换主角外观。
- `UExpeditionLoadoutComponent` 优先把现有 CC0 步枪挂到当前人物外观的 `Wrist.R` 骨骼。

## 验证

- 最新主线整合分支 `AshFarmEditor` Development 编译成功。
- Astronaut 和 SWAT SkeletalMesh 导入脚本返回 0 错误，只有绑定姿势矩阵警告。
- GameFork 战斗 Automation 和 M0 回归证据保留在前一份 [GameFork 战斗交付说明](GameFork_Combat_交付说明.md) 中。
- 需要在 UE 编辑器 PIE 中看实际角色位置、动画和枪械握持视觉。自动启动 PIE 脚本在此前环境没有产生报告，因此没有把未观察到的画面结果宣称为通过。
