# Ash Farm

**CS423 · Designing for Virtual Environments · Group 16**

## Download and play

| Platform | Get the game | What to open |
| --- | --- | --- |
| **Windows PC** | **[Download the Windows game · 1.10 GB](https://github.com/MagicVVu/ash-farm/releases/download/cs423-02b189c/AshFarm-Windows-x64.zip)** | Extract the whole ZIP. Run **AshFarm.exe**. No headset or Unreal Editor required. |
| **Team’s Meta Quest 3S** | **Already installed on the headset** | [Open Ash Farm in the headset library](#quest-3s). No PC, cable or download required. |
| **PCVR with Quest Link** | [Same Windows game](https://github.com/MagicVVu/ash-farm/releases/download/cs423-02b189c/AshFarm-Windows-x64.zip) | [Connect Link first](#pcvr), then start the game with `-vr`. |
| **Another Quest 3S** | [Download the UE project](https://github.com/MagicVVu/ash-farm/archive/refs/heads/main.zip) | [Build and install an APK over USB](Docs/VR/README.md#building-and-updating-over-usb). The release contains the Windows build only. |
| **Source and models** | [Download project ZIP](https://github.com/MagicVVu/ash-farm/archive/refs/heads/main.zip) · [Browse C++](Source/AshFarm) · [Model files](ArtSource) | [Build from source](#source-project) to open the editable project in Unreal Engine 5.8. |

[Install and launch](#install-and-launch) · [First harvest](#first-harvest) · [Controls](#controls) · [Project overview](#project-overview) · [Code and assets](#code-and-assets)

## Install and launch

### Windows PC

1. On the [release page](https://github.com/MagicVVu/ash-farm/releases/tag/cs423-02b189c), expand **Assets** and download **AshFarm-Windows-x64.zip**. Skip the automatic **Source code** downloads if you just want to play.
2. Choose **Extract All**. Open the extracted folder and run **AshFarm.exe** beside `START_HERE.txt`. Keep the `Engine` and `AshFarm` subfolders together with the executable.
3. Wait for the sunrise to finish. Scroll through **Keyboard and mouse controls** and press **Esc** or click **Close**. You start in the overhead farm view. Select **Guide** at the bottom of the screen to reopen the instructions.

If Windows reports a missing Visual C++ runtime, run the included `Engine\Extras\Redist\en-us\vc_redist.x64.exe`. The game uses DirectX 12 with hardware ray tracing off. For a DirectX 11 fallback, open PowerShell in the extracted folder and run `.\AshFarm.exe -d3d11 -nohmd`.

### Quest 3S

1. Put on **the team’s headset** and wake both Touch controllers. Stay in standalone mode with Quest Link closed.
2. Open **App Library** and select **Ash Farm**. If the icon is missing from the regular list, switch the library filter to **Unknown Sources**. The APK is already installed on this device.
3. In **Touch Controls**, use **A** for the next page and **B** for the previous page. Squeeze the **right grip** on the side of the controller to close the panel. If someone has already read the guide, the farm may appear directly.
4. To reopen the guide, holster your weapon, squeeze the **right grip** and select **Controls** in the backpack. If tracking was interrupted, release both grips and triggers and centre both sticks.

**Installing on another Quest 3S.** Download the [source project](https://github.com/MagicVVu/ash-farm/archive/refs/heads/main.zip) on a Windows PC. Follow the [Android setup guide](Docs/VR/README.md#building-and-updating-over-usb) for UE 5.8.4. Connect the headset by USB, allow USB debugging and run `./Tools/VR/PackageQuest.ps1 -Install` in PowerShell from the project root. Once installed, disconnect the cable and open the game from the headset library.

| Windows · first launch | Quest · Touch guide |
| --- | --- |
| ![Keyboard and mouse controls over the farm](Docs/Review/guide0.png) | ![The first Touch Controls page with a controller pointer](Docs/VR/Controls.png) |

*Windows images come from the packaged game. The Touch interface is shown in an Unreal Editor preview with simulated controllers.*

### PCVR

Use this optional mode to run the game on a PC and view it through the headset. For the preinstalled app, follow [Quest 3S](#quest-3s) instead.

1. Open Meta Horizon Link on the PC. Set it as the active OpenXR runtime. Start USB Link or Air Link from the headset and connect to the PC.
2. Open PowerShell in the folder containing **AshFarm.exe** and run `.\AshFarm.exe -vr`. From the editable project, use [Play-Quest-PCVR.cmd](Play-Quest-PCVR.cmd) or **VR Preview**.
3. Check for stereo vision and the cyan controller pointer. If the game stays on the monitor, close it, confirm the Link session and reopen it. [OpenXR setup and troubleshooting](Docs/VR/README.md#pcvr-launch)

## First harvest

Choose one of the six planted beds without a greenhouse. On Quest, walk to the edge of the bed and aim at the soil. Squeeze the **right trigger** when the cyan ray ends in an amber dot. Release it between selections. On Windows, stay in the [overhead farm view](Docs/Review/farm.png).

| Interaction | Windows | Quest 3S | Visible result |
| --- | --- | --- | --- |
| **Inspect an object** | Left-click a bed. | Point at a bed and pull the trigger. | The panel identifies the crop, its growth and watering count. |
| **Change the environment** | Choose **Fit greenhouse** or press **U**. | Choose **Cover / 3 mats**. | A greenhouse appears over the selected bed. Three materials are spent. Growth gains a 25% bonus. |
| **Water the crop** | Click **Water**. | Select **Water / 1 bottle**. | At 50% growth, the second watering changes the count from 1/2 to 2/2 and uses one bottle. |
| **Harvest and store** | Choose **Harvest** once ripe, then press **2**. | Select **Harvest**, close the panel with the **right grip**, then press **B** to pack the crop. | The bed clears. Open the backpack to see the increased quantity. |

If the Quest panel is closed, you can also point at a ripe crop and pull the right trigger to pick it directly. Press **B** to pack it.

All six beds have already been watered once. Irrigation uses bottles from the backpack. The pump maintains a separate utility water reserve. To try a pickup without waiting for a harvest, open a cabinet in a street building, select a ration inside and pack it.

## Controls

In the Windows farm view, right-click open ground to walk there and scroll to zoom. **G** switches to first person and back. **V** switches between the farm and shoulder views.

| Action | Windows on foot | Quest Touch |
| --- | --- | --- |
| Walk and turn | **WASD** and mouse in first person | Left stick to walk. Flick right stick to turn 30°, then centre it. |
| Sprint | Hold **Shift** | Hold left trigger while walking |
| Inspect, open or take | Aim and press **E** | Point and squeeze right trigger |
| Backpack | **B** | Right grip with empty hands. Close panels before walking. |
| Eat / pack an item in hand | **1** / **2** | **A** / **B** |
| Draw or holster a weapon | **1** or **2** | **A** or **B**, when no supplies are in hand |
| Aim / fire / reload | Right-click / left-click / **R** | Right grip / right trigger / click right stick |
| Enter or exit a vehicle | **F** when stopped | **X** when stopped |
| Jetpack | **J** to start, **Space** to climb, **Ctrl** to descend | **Y** to start, right stick up or down for altitude |

Hold descent to land. Toggling the jetpack off in midair causes a fall. On Quest, hold the **left grip** on foot to check vitals. During flight, squeeze it once to advance a gear. When aiming a gun on Quest, point away from interactive objects before firing.

| Windows · backpack and loadout | Quest · backpack preview |
| --- | --- |
| ![Windows inventory with two weapon slots, food and building materials](Docs/Review/backpack.png) | ![Touch inventory, weapon selection and controls shortcut](Docs/VR/Backpack.png) |

[Full Touch controls](Docs/VR/README.md#touch-controls) · [Keyboard guide](Docs/Review/guide0.png)

## Project overview

Ash Farm is a single-player survival and farming game set in a ruined New York. The player starts at Greyline Base in Brooklyn with a seven-day recovery goal. The fields supply food, city buildings hold supplies and the Old Basin is the source of the spreading contamination.

![First-person view from the path between the crops towards the seed vault](Docs/Review/first-person.png)

**Greyline Base.** Follow the central path to the entrance marked **04 / SEED VAULT**. Stand on the glowing lift pad and select the command deck. Back at ground level, tend crops, assign workers and place defences before the infected reach the gates at night.

**New York.** Search apartments and shops, open drawers and break individual window panes. A truck, motorcycles, a tank, a vertical take-off aircraft and a five-speed jetpack provide different views of the same streets. Giant creatures can damage relay buildings in stages. Players can use recovered materials to rebuild them.

![Jetpack flight above the bridge and New York skyline in the Windows release](Docs/Review/skyline.png)

**The Old Basin.** Follow Route 04 south from the city. A ring road connects three territories around the Astral Regent. In the sanctuary, open the gate, restore the utilities and activate the altar. Watch the guardian’s attack cues to time a dodge or counter.

**Interaction design.** Desktop players can inspect a plot from above. VR players approach the same plot and select it with a tracked controller. Both actions update the same crop and inventory systems. The standalone headset reduces distant detail and dynamic shadows to limit rendering work.

## Code and assets

| Area | Project files |
| --- | --- |
| World layout | [New York](Docs/Look/NYC.svg) · [Basin plan](Docs/Caldera/Plan.svg) · [Territories](Docs/Caldera/Territories.svg) · [City generation](Source/AshFarm/Private/BasinCityArt.cpp) |
| Team modelling | [Seed depot](ArtSource/Greyline/Greyline.blend) · [Rover](ArtSource/Rover/Rover.blend) · [Wildlife](ArtSource/Fauna) · [Basin models](ArtSource/Caldera) · [Flight poses](ArtSource/Survivor/Flight) |
| Interaction | [Controller tracking](Source/AshFarm/Private/FarmVRRig.cpp) · [VR panels](Source/AshFarm/Private/FarmVRPanel.cpp) · [Planting beds](Source/AshFarm/Private/PlantBed.cpp) · [Greenhouses](Source/AshFarm/Private/GreenhouseCoverComponent.cpp) |
| Production and tests | [Audio](Tools/Audio/README.md) · [Automated tests](Source/AshFarm/Private/Tests) · [Integration checks](Tools/Integration/verify_main.py) · [VR tests](Tools/VR) |

Third-party resources include [PolygonFarm props](Content/PolygonFarm), [Epic’s Manny rig](ArtSource/Survivor/README.md), [Quaternius assets](ArtSource/Combat/ASSET_SOURCES.md) and [Poly Haven materials](ArtSource/Greyline/Wallcoverings/README.md).

### Source project

1. [Download the UE project](https://github.com/MagicVVu/ash-farm/archive/refs/heads/main.zip) or clone `https://github.com/MagicVVu/ash-farm.git`. Extract to a short path such as `C:\UE\AshFarm`.
2. Install Unreal Engine **5.8** and Visual Studio with **Game development with C++**, MSVC and a Windows SDK. Imported meshes and maps are included. Blender is optional.
3. Open [AshFarm.uproject](AshFarm.uproject) and accept the module rebuild. If needed, generate Visual Studio project files and build **AshFarmEditor** for **Development Editor / Win64**.
4. Open `/Game/0_/Maps/Main` and press **Play**. The city, farm and basin finish loading at runtime.

The [Windows release](https://github.com/MagicVVu/ash-farm/releases/tag/cs423-02b189c) uses [game revision 02b189c](https://github.com/MagicVVu/ash-farm/tree/02b189cda2223c0f164bfbfbf8264e1bea9fe22e) and UE 5.8.3. Hardware ray tracing and ray tracing proxies are disabled in the Windows package. The editable project keeps its original renderer settings.

[Development notes in Chinese](README.zh-CN.md)
