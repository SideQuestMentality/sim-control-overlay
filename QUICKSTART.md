# Sim Control Overlay | Quick start

**Windows x64 · v0.1.0-alpha.1**

You can try the dashboard on its own if you don't have OBS or controllers yet.

Sim Control Overlay is an independent third-party tool that works with OBS
Studio. The OBS Project does not develop or endorse it.

[Install](#install) · [Add to OBS](#add-it-to-obs) · [Use your controllers](#use-your-controllers) · [Troubleshooting](#if-something-goes-wrong) · [Compatibility](#compatibility)

## Install

Close OBS and exit any running dashboard from the system tray. If you're
updating or switching packages, read [Keep your profiles](#keep-your-profiles)
first. Choose one installation method.

**Windows installer (recommended)**

1. Run the file ending in `-setup.exe` and approve the administrator prompt.
2. Leave **OBS Studio plugin (all users)** selected for OBS support.
3. Finish installation. If the dashboard doesn't open, choose
   **Sim Control Overlay** from the Windows Start menu.

**Portable ZIP**

1. Right-click the file ending in `-portable.zip` and choose **Extract All**.
   Pick a writable folder such as Documents.
2. Keep `portable.ini` beside `SimControlOverlay.exe`. This keeps your
   profiles in the extracted folder.
3. For OBS support, follow [ZIP plugin setup](#zip-plugin-setup).
4. Double-click the extracted `SimControlOverlay.exe`.

## Start the dashboard

On first launch, click **Try Demo** in **Controller setup**. If you're
already on the main dashboard, click **Demo**. Both sticks should move
on their own under **Demo mode**.

**Keep the dashboard running.** Minimize it to the system tray to get it
out of the way. Closing it stops the feed to OBS.

Next, add the overlay to your existing OBS scene. When you switch from Demo
mode to your controllers, you can keep the same source.

## Add it to OBS

These steps use the English menus in 64-bit OBS Studio 33.0.3 with
Direct3D 11. Leave the demo running.

1. Open OBS. In **Scenes**, select your existing gameplay scene.
2. Click **+** at the bottom of **Sources**. If that list is hidden,
   open **Docks → Sources**.
3. In **Add Source**, click **Sim Control Overlay** under **Source Type**.
4. Leave **Make source visible** checked. Click **Add a new Sim Control Overlay**.
5. In **Properties**, set **Show** to **Combined** and click **OK**.
6. In **Sources**, place the overlay above your game capture. Select the
   overlay, drag a corner in the preview to resize it, then drag inside
   the outline to move it. Leave **Color Key** off.

**Check the result.** Look for two moving panels marked **DEMO** over
your game. In Studio Mode, check **Program** before recording. If the
overlay is only in **Preview**, use **Transition** when you're ready
to send the scene to the output.

In **Controls**, click **Start Recording**, wait about ten seconds and
click **Stop Recording**. Choose **File → Show Recordings** and play the
newest clip. Can you read the labels without covering your instruments?

## Use your controllers

1. Connect your devices. Return to the dashboard and click **End demo**.
   Empty panels disappear from OBS until you assign a device.
2. Click **Set up** or press **F2**.
3. Click **Detect** on the side you want. Press a button or move one
   control firmly while keeping other devices still. Repeat for the other
   side if needed. For two sticks, you can instead click **Quick Setup**
   and follow the prompts for the left stick, then the right.
4. Check the names and move each device separately. Click **Swap sides**
   if needed, then **Save assignments**.
5. Match each panel to the device you assigned.

   | Device | Dashboard setting |
   | --- | --- |
   | Stick | Enable **Buttons** under the stick to show presses. |
   | Throttle | Press **T**, select the assigned **Panel** and throttle **Layout**, then click **Save live**. |
   | Pedals | Press **R**, select the assigned **Panel** and rudder **Layout**, then click **Save live**. |

Check OBS again. The **DEMO** labels should be gone. Move each device
separately, then together, and check that each panel follows the right device.

**One controller?** Right-click the overlay in **Sources**, open **Properties**
and set **Show** to the assigned **Left panel** or **Right panel**. Click **OK**.

**Separate corners?** Set the first source to **Left panel**. Repeat steps
2–6 under [Add it to OBS](#add-it-to-obs) to create a second source,
choosing **Right panel** instead of **Combined**. Move each independently.

## If something goes wrong

**Sim Control Overlay is missing from Source Type**

1. Exit OBS and the dashboard.
2. For an installed copy, rerun setup with **OBS Studio plugin (all users)**
   selected. For a portable copy, check [ZIP plugin setup](#zip-plugin-setup).
3. Restart the dashboard and OBS, then check **Sources → +** again.

**The source is there, but the picture looks wrong**

| Symptom | What to try |
| --- | --- |
| Nothing appears over the game | Turn on the eye icon beside the overlay in **Sources** and drag it above the game. Try **Demo** to check the picture without hardware. |
| **Open Sim Control Overlay** | Start the dashboard and leave it running. |
| Frozen picture | If the dashboard says **Output paused**, press **P** there to resume. |
| One blank panel | An empty side is transparent. Press **F2** to check assignments and verify **Show** in the OBS source properties. |
| **Disconnected** | Reconnect the assigned device. If you changed USB ports, press **F2**, detect it again and save. |
| Wrong lever or brake moves | Press **T** or **R** and choose the panel. Change **Live axis** from **Auto** to the matching axis. Use **Flip** for reversed travel. Click **Save live** and retest. |

**If you can't install the plugin, use Window Capture**

1. On the dashboard, use **F6** to select **Combined**. If the output
   window is closed, press **F5** to open it. Use **F4** to select magenta.
2. In the OBS scene, click **+** under **Sources** and add a new **Window Capture**.
   Select **Sim Control Overlay - OBS Overlay** and disable cursor capture.
3. Right-click the Window Capture source and choose **Filters**. Under
   **Effect Filters**, add **Color Key** and set the custom color to
   magenta (`#FF00FF`). Keep the output window open and unminimized.

## Compatibility

The dashboard displays up to two panels at a time. With a stick, throttle
and pedals, choose which two you want viewers to see.

| Setup | What has been checked |
| --- | --- |
| Windows x64 and OBS | I tested the portable dashboard with an existing plugin on Windows x64. I checked installation, removal and rollback in isolated test folders. A clean Windows installation and upgrades between numbered releases still need testing. Plugin discovery and rendering were checked with OBS Studio 33.0.3 and Direct3D 11. |
| Two VKB Gladiator NXT sticks (HOSAS) | Physical tests covered X/Y travel, twist, buttons and simultaneous movement. |
| Stick and throttle (HOTAS) | Simulated throttle tests covered Logitech X56, Thrustmaster TWCS, Honeycomb Bravo and Thrustmaster TCA Boeing and Airbus layouts. Generic layouts cover one to six levers. |
| Rudder pedals | Simulated tests covered Thrustmaster TFRP and Logitech Pro Flight layouts. Generic layouts show rudder alone or rudder with independent toe brakes. |

A named layout describes what the panel shows. Physical throttle and
pedal models still need verification. Check each axis and direction on
your hardware before recording.

## Keep your profiles

With the dashboard closed, back up the folder containing your profiles.
Installed copies use `%LOCALAPPDATA%\SimControlOverlay`. Portable copies
save beside `SimControlOverlay.exe`.

To switch folders, copy `ControlVisualizer.ini` and `ControlVisualizer-*.ini`
without overwriting existing files. Keep the originals and leave the
portable marker with the portable copy.

Keep the dashboard and plugin on the same version. For an installer-managed
plugin, use the matching installer to update or roll back both components.
Uninstalling preserves profiles and OBS scenes. Removing the shared plugin
affects all Windows users.

**Moving from a private build or a manually copied plugin?** Close OBS
and move the old plugin folder outside all OBS plugin directories before
running the installer. Keep its matching dashboard for rollback. Existing
native sources retain their source ID. For Window Capture, reselect
**Sim Control Overlay - OBS Overlay**.

## ZIP plugin setup

If the installer manages your plugin, use the installer for updates.
Otherwise, with OBS closed, follow these steps.

1. In File Explorer, open `%ProgramData%\obs-studio\plugins`. Create the
   `plugins` folder if needed.
2. Copy the entire `sim-control-overlay` folder from the extracted ZIP
   into that folder. Keep the DLL and the `data` folder together.
3. Check that the folder name appears only once in the DLL path.

   `%ProgramData%\obs-studio\plugins\sim-control-overlay\sim-control-overlay.dll`

Return to step 4 under **Portable ZIP** to start the dashboard.

## Report a problem

Read the [feedback guide](https://github.com/SideQuestMentality/sim-control-overlay/blob/v0.1.0-alpha.1/FEEDBACK.md), then use
[GitHub Issues](https://github.com/SideQuestMentality/sim-control-overlay/issues). Reports are public.

Include your app, Windows and OBS versions, package type, controller models
and whether you used demo or live input. Describe what you tried, what
you expected and what happened. Keep raw profiles private and remove
personal information from screenshots.
