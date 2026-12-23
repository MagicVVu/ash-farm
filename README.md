# Ash Farm

**CS423 · Designing for Virtual Environments · Group 16**

Unreal Engine 5.8 · C++ · OpenXR · Meta Quest 3S · Windows x64

[Play on Quest](#quest-3s) · [Play on PC](#windows-pc) · [Try the interactions](#first-harvest) · [PCVR](#pcvr) · [Build from source](#source-project) · [Models and code](#inside-the-project) · [中文手册](README.zh-CN.md)

![The black dragon above the four towers of Greyline Base in Brooklyn](Docs/Farmstead/Onyx/Dragon.png)

Six planted beds surround the main path at Greyline Base. Grow a crop under glass, search Brooklyn for supplies, then follow Route 04 to the Old Basin. The same farm can be explored at a desk or at ground level in VR.

| Where you are playing | Start here | What you need |
| --- | --- | --- |
| **Team’s Quest 3S** | Open **Ash Farm** in the headset library | The APK is already installed. Use both Touch controllers. |
| **Windows PC** | [Download the Windows game](https://github.com/MagicVVu/ash-farm/releases/download/cs423-02b189c/AshFarm-Windows-x64.zip) | Extract the entire ZIP. No editor or headset required. |
| **PC with a linked Quest** | [PCVR setup](#pcvr) | A Link session and a Windows OpenXR runtime |
| **Reviewing the project** | [UE project ZIP](https://github.com/MagicVVu/ash-farm/archive/refs/heads/main.zip) · [Code and models](#inside-the-project) | The project ZIP contains the editable files. Use the Windows game above to play directly. |

## Quest 3S

**Use the supplied headset on its own.** Leave Quest Link closed. There is no need to download an APK, connect a USB cable or install Unreal Engine. For another headset, follow the [standalone build and installation steps](Docs/VR/README.md#building-and-updating-over-usb).

1. Wake the headset and both controllers. Open **App Library** and find **Ash Farm**. If it is absent from the regular list, select the **Unknown Sources** filter.
2. Launch **Ash Farm**. Wait through the sunrise while the world loads. On a first launch the **Touch Controls** panel opens. Use **A** for the next page, **B** for the previous page, then squeeze the **right grip** on the side to close it. If this headset has been used before, you may go straight to the farm.
3. Move with the **left stick** in the direction you are looking. Flick the **right stick** left or right for a 30° turn. Let it return to centre between turns.
4. Walk across a short side path to a planting bed. Aim the right controller at the soil. When the cyan ray ends in an amber dot, squeeze the **right trigger** with your index finger. Release it before selecting a panel button. Try the [first harvest](#first-harvest).
5. Close panels with the **right grip** before walking away. With empty hands, squeeze it again to open the backpack. Select **Controls** to revisit the guide.

| On foot | Touch controls |
| --- | --- |
| Move faster / check vitals | Hold the left trigger while walking / hold the left grip |
| Use an object, open a cabinet or take supplies | Point and squeeze the right trigger. Open the door first, then select the item inside. |
| Food or water in hand | **A** uses one portion. **B** stores the rest in the backpack. |
| Draw or holster | **A** or **B** selects a weapon slot. Press the same button again to put it away. |
| Aim / fire / reload | Right grip toggles sights. Aim away from interactable objects and pull the right trigger to fire. Click the right stick to reload. |
| Drive / fly | **X** boards a nearby vehicle or exits when stopped. **Y** starts the jetpack. Hold the right stick down to land. Pressing **Y** in flight cuts thrust. |

**If input stops**, close the current panel, release both triggers and grips, and centre the sticks. Step closer if the pointer misses. Aiming at intact glass blocks pickup. If you have just put the headset back on, wait for tracking to return.

[Touch guide preview](Docs/VR/Controls.png) · [Backpack](Docs/VR/Backpack.png) · [Detailed Quest guide](Docs/VR/README.md)

<details>
<summary>Explore the base in VR</summary>

Find the glowing lift pad inside the entrance marked **04 / SEED VAULT**. Stand on the pad and pull the right trigger. Release the trigger, point at the command deck button and squeeze again. Stay on the pad until the view changes. Use the same control to return to the lobby. For a second destination, visit Joy at the ground-floor counter of the medical centre.

The images below show the in-game panels in an editor preview with simulated controllers.

| First launch | Backpack |
| --- | --- |
| ![Touch controls showing the pointer and movement](Docs/VR/Controls.png) | ![Backpack with weapon slots and supplies](Docs/VR/Backpack.png) |

</details>

## Windows PC

1. Download **[AshFarm-Windows-x64.zip](https://github.com/MagicVVu/ash-farm/releases/download/cs423-02b189c/AshFarm-Windows-x64.zip)** from the [Windows release](https://github.com/MagicVVu/ash-farm/releases/tag/cs423-02b189c). The automatically generated **Source code** archives are for development.
2. Use **Extract All** to a writable folder such as `C:\Games\`. Keep `AshFarm.exe`, `Engine` and the `AshFarm` subfolder together.
3. Open `AshFarm-Windows-x64` and double-click **AshFarm.exe**. Wait for the sunrise to finish. Scroll through **Keyboard and mouse controls** and click **Close** or press **Esc**. Select **Guide** at the bottom of the farm view to read it again.
4. Start in the overhead farm view. **Left-click** a bed to inspect it. Use the panel buttons or **E** to act. **Right-click** open ground to walk there. Scroll to zoom.

| On foot | Keyboard and mouse |
| --- | --- |
| Change view | **G** toggles first person. **V** toggles the shoulder view from the farm. |
| Move and explore | **WASD** moves, **Shift** sprints, **Space** jumps, **Ctrl** crouches. Walk towards a low wall and jump to vault. |
| Interact | Aim at an object and press **E**. Open a drawer, then aim at the contents and press **E** again. |
| Backpack / supplies | **B** opens the backpack. With food in hand, **1** eats one portion and **2** stores the rest. |
| Weapons | **1** or **2** draws or holsters a weapon. Right-click toggles aim, left-click fires and **R** reloads. |
| Drive / fly | **F** enters or exits a stopped vehicle. **G** switches the driving camera. **J** starts the jetpack, **Space** climbs and **Ctrl** descends to land. |

**Troubleshooting.** If Windows reports a missing Visual C++ runtime, run the bundled `Engine\Extras\Redist\en-us\vc_redist.x64.exe` and try again. The Windows download uses DirectX 12 with hardware ray tracing off for compatibility. To try the DirectX 11 fallback, open PowerShell in the extracted folder and run `.\AshFarm.exe -d3d11 -nohmd`.

[Keyboard guide preview](Docs/VR/Keyboard.png) · [Vehicle controls](Docs/Rover/README.md) · [Inventory and supplies](Docs/Supplies.md)

## First harvest

Start on the central path. Pick an uncovered bed with a growing crop. You can inspect a crop and build a greenhouse without waiting for a full harvest.

| Action | Quest 3S | Windows farm view | What to look for |
| --- | --- | --- | --- |
| **Inspect** | Point at a bed and pull the trigger. | Click the bed once. | The panel identifies the crop and shows its growth and watering count. |
| **Change the environment** | Select **Cover / 3 mats**. | Click **Fit greenhouse** or press **U**. | A greenhouse appears over that bed. Three materials are spent and the growth bonus reads **+25%**. |
| **Water** | Select **Water / 1 bottle**. | Click **Water**. | At 50% growth the crop needs a second watering. The count changes from 1/2 to 2/2 and the backpack loses one bottle. |
| **Select and store** | Point at the ripe crop, pull the trigger and press **B** to pack it. | Click **Harvest** and press **2** to pack it. | The crop leaves the field. Open the backpack to see the increased quantity. |

The six starter beds have already received their first watering. The well holds utility water. Crop watering uses **bottled water in the backpack**. For a quicker pickup, open a cabinet in a street building, take a ration and pack it.

| Bed 00 before watering · 6 bottles | Same bed after watering · 5 bottles |
| --- | --- |
| ![Desktop field inspection shows one of two waterings at half growth](Docs/Review/NeedsWater.png) | ![The panel now reads Watering complete and the backpack has one fewer bottle](Docs/Review/Watered.png) |

## PCVR

Use this optional route if the **PC** should render both eyes. The preinstalled standalone app on the team's headset runs independently.

1. On a VR-capable PC, open Meta Horizon Link and make it the active OpenXR runtime. Start a USB Link or Air Link session in the headset before opening the game.
2. In the extracted Windows game folder, open PowerShell and run `.\AshFarm.exe -vr`. With the editable project and build tools installed, you can instead run [Play-Quest-PCVR.cmd](Play-Quest-PCVR.cmd) or use **VR Preview** in the editor.
3. Look for a stereo view and a tracked cyan pointer. Use the [Quest controls](#quest-3s). If the game stays on the monitor, close it, confirm that Link is active and relaunch. Use `.\AshFarm.exe -nohmd` for desktop only.

[OpenXR and Link setup](Docs/VR/README.md#pcvr-launch) · [Standalone Quest packaging for developers](Docs/VR/README.md#building-and-updating-over-usb)

## Source project

1. [Download the editable project](https://github.com/MagicVVu/ash-farm/archive/refs/heads/main.zip) or clone `https://github.com/MagicVVu/ash-farm.git`. Extract to a short path such as `C:\UE\AshFarm`.
2. Install Unreal Engine **5.8** and Visual Studio with **Game development with C++**, MSVC and a Windows SDK. The imported meshes and maps are included. Blender is optional.
3. Open [AshFarm.uproject](AshFarm.uproject) and accept the module rebuild. If needed, generate Visual Studio project files and build **AshFarmEditor** for **Development Editor / Win64**.
4. Open `/Game/0_/Maps/Main` and press **Play**. Parts of the city, farm and basin are created at runtime. Allow the initial shader compilation to finish.

The [Windows release](https://github.com/MagicVVu/ash-farm/releases/tag/cs423-02b189c) uses [game revision 02b189c](https://github.com/MagicVVu/ash-farm/tree/02b189cda2223c0f164bfbfbf8264e1bea9fe22e) and UE 5.8.3. To match its render settings, disable hardware ray tracing and ray tracing proxies in a separate packaging copy. The development project retains its original renderer settings.

## Inside the project

| Explore | Design and implementation |
| --- | --- |
| [New York and Greyline Base](Docs/Look/NYC.svg) | [Station architecture](Docs/Farmstead/Onyx/README.md) · [Street interiors](Docs/Storeys/README.md) · [City generation](Source/AshFarm/Private/BasinCityArt.cpp) |
| [The Old Basin](Docs/Caldera/Plan.svg) | [Three territories](Docs/Caldera/Territories.svg) · [Caldera models](ArtSource/Caldera) · [Landmark construction](Tools/Caldera/effigy.py) |
| [Team model files](ArtSource) | [Seed depot](ArtSource/Greyline/Greyline.blend) · [Rover](ArtSource/Rover/Rover.blend) · [Animal families](ArtSource/Fauna) · [Flight poses](ArtSource/Survivor/Flight) |
| [Gameplay source](Source/AshFarm/Private) | [Touch controllers and pointer](Source/AshFarm/Private/FarmVRRig.cpp) · [VR panels](Source/AshFarm/Private/FarmVRPanel.cpp) · [Field simulation](Source/AshFarm/Private/PlantBed.cpp) · [Greenhouse](Source/AshFarm/Private/GreenhouseCoverComponent.cpp) |
| [Automated checks](Source/AshFarm/Private/Tests) | [Integration runner](Tools/Integration/verify_main.py) · [VR tests](Tools/VR) · [Audio system](Tools/Audio/README.md) |

**Asset credits.** The project uses [PolygonFarm props](Content/PolygonFarm), [Epic’s Manny rig](ArtSource/Survivor/README.md), [Quaternius assets](ArtSource/Combat/ASSET_SOURCES.md) and [external surface materials](ArtSource/Greyline/Wallcoverings/README.md). See the [Chinese development guide](README.zh-CN.md) for additional build notes, milestones and scene references.
