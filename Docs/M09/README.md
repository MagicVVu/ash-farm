# Main 天气效果（保持现有操作页不变）

此增量基于 GitHub `main` 276a1a1。`FarmWeather` 是纯环境粒子：晴/多云/阴天维持现有循环；雨使用项目现有 `/Game/PolygonFarm/FX/FX_Rain`；雪使用无碰撞、随玩家视点循环的轻量雪花实例。`FarmWeather Clear|Cloudy|Overcast|Rain|Snow` 是非 Shipping 开发控制台命令，不新增按钮或改动操作页面。天气仅影响光照强弱、色调/雾和粒子，不套用酸雨设施伤害；原有酸雨、沙暴和辐射的自动灾害/防护规则不变。

验证：UE 5.8 Win64 Development `AshFarmEditor` build 已通过。将游戏控制台切换 `Rain`、`Snow` 和 `Clear`，检查粒子显示及雨雪互斥/清除；检查夜间、暂停、旅行/玩家替换期间场景结束时不残留效果。主 UI 未改。
