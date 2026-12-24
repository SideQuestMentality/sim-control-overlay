# Sim Control Overlay

Show viewers what you do with each hand as you fly. Sim Control Overlay
adds up to two transparent panels to your gameplay in OBS Studio. They
show stick movement, throttle position, rudder and brake inputs, and
button presses.

With two sticks, viewers can watch you strafe with your left hand while
you keep your aim steady with your right. For a tutorial, label buttons
**Boost** or **Landing gear** so viewers can follow each action.

Sim Control Overlay is an independent third-party tool that works with OBS
Studio. The OBS Project does not develop or endorse it.

![Two simulated sticks move and buttons light up in Classic, Alpine, Night Vector and Orbital.](docs/images/tour.gif)

**Demo mode** shows simulated inputs. [Compare the four themes in a still image](docs/images/themes.png).

[Install](#install-sim-control-overlay) · [Try the demo](#start-the-demo) · [Add to OBS](#add-the-overlay-to-an-existing-obs-scene) · [Connect controllers](#switch-from-demo-to-your-controllers) · [Change the layout](#change-the-layout-in-obs) · [Customize](#customize-the-overlay) · [Troubleshooting](#troubleshooting)

## Before you start

Use the **dashboard** to choose which inputs to show. Use the **OBS plugin**
to place them over your game. We'll start with simulated controls so you
can check the overlay in a recording before connecting any hardware.

- **To try the dashboard**, all you need is 64-bit Windows.
- **To record the overlay**, you'll also need 64-bit OBS Studio with
  Direct3D 11 and an existing scene that shows your game. This walkthrough
  uses the English menus in OBS Studio **33.0.3**.

## Install Sim Control Overlay

Choose **one** of the two Windows packages for `v0.1.0-alpha.1`. Both
include the dashboard and plugin. This alpha is unsigned. The **Source code**
archives are for people who want to build the app themselves.

[Windows installer](https://github.com/SideQuestMentality/sim-control-overlay/releases/download/v0.1.0-alpha.1/SimControlOverlay-v0.1.0-alpha.1-windows-x64-setup.exe) · [Portable ZIP](https://github.com/SideQuestMentality/sim-control-overlay/releases/download/v0.1.0-alpha.1/SimControlOverlay-v0.1.0-alpha.1-windows-x64-portable.zip) · [SHA-256 checksums](https://github.com/SideQuestMentality/sim-control-overlay/releases/download/v0.1.0-alpha.1/SHA256SUMS.txt)

Close OBS before installing. If you're updating, exit the dashboard from
the system tray and [back up your profiles](QUICKSTART.md#keep-your-profiles) first.

### Windows installer (recommended)

1. Download and run the file ending in `-setup.exe`. Approve the Windows
   administrator prompt.
2. Leave **OBS Studio plugin (all users)** selected. Clear this option only
   if you want to try the dashboard on its own.
3. Complete the installation. If the dashboard doesn't open automatically,
   open **Sim Control Overlay** from the Windows Start menu.

<details>
<summary>Use the portable ZIP instead</summary>

If the installer already manages your OBS plugin, use it for plugin updates.
Replacing the DLL by hand can block future updates.

1. Download the file ending in `-portable.zip`. Right-click it, select
   **Extract All** and choose a writable folder such as Documents.
2. Open the extracted folder. Keep `portable.ini` beside `SimControlOverlay.exe`
   so your profiles stay in that folder.
3. If you're adding the plugin for the first time, copy the entire `sim-control-overlay`
   folder from the extracted ZIP. In File Explorer, open
   `%ProgramData%\obs-studio\plugins` and paste the folder there. Create
   the `plugins` folder if needed. Keep the DLL and its `data` folder together.
4. Return to the extracted folder and double-click `SimControlOverlay.exe`.

</details>

## Start the demo

1. On first launch, click **Try Demo** in **Controller setup**. If you're
   already on the main dashboard, click **Demo** or press **F3**.
2. Check that the dashboard says **Demo mode** and both sticks move on
   their own. Leave the demo running while you open OBS.

![Sim Control Overlay dashboard in Demo mode with two simulated stick previews and the End demo button.](docs/images/dashboard-demo.png)

**Keep the dashboard running.** You can minimize it to the system tray.
Closing it stops the feed to OBS.

## Add the overlay to an existing OBS scene

### Select your scene and add the source

1. Open **OBS Studio** and find the **Scenes** and **Sources** lists.
   If either is missing, open **Docks** in the top menu and click the
   name of the missing list.
2. In **Scenes**, click your existing gameplay scene. The **Sources** list
   now shows the items in that scene, including the source for your game.
3. Click the **+** at the bottom of **Sources**. This opens **Add Source**.
   The **+** under **Scenes** would create a separate scene.
4. In the **Source Type** list, scroll down and click **Sim Control Overlay**
   once. [Can't find it?](#troubleshooting)
5. Leave **Make source visible** checked and click **Add a new Sim Control Overlay**.
   OBS names the source for you and opens its **Properties** window.
6. Open the **Show** list and select **Combined**. You should see two moving
   panels marked **DEMO** in the source preview.
7. Click **OK**. **Sim Control Overlay** now appears in your scene's
   **Sources** list.

### Position the overlay over your game

1. In **Sources**, check that **Sim Control Overlay** sits above the source
   that shows your game. If it's lower in the list, drag it above the game
   so the panels appear on top.
2. Select **Sim Control Overlay**. In the scene preview, look for an
   outline around both panels.
3. Drag a corner handle to resize both panels together.
4. Drag inside the outline to move them clear of important instruments or text.
5. Click the open padlock beside the overlay in **Sources** to lock it in
   place. Click the padlock again whenever you want to move it.

The plugin handles transparency. Leave **Color Key** off. For more help
with moving and resizing sources, see the [OBS Sources Guide](https://obsproject.com/kb/sources-guide).

### Check a short recording

1. Make sure your game and both moving panels are visible. If you use
   **Studio Mode**, check the **Program** view. If the overlay is only in
   **Preview**, click **Transition** when you're ready to send that scene
   to the output.
2. In the **Controls** panel, click **Start Recording**. Let the demo run
   for about ten seconds, then click **Stop Recording**.
3. Choose **File → Show Recordings**. Open the newest clip and check
   that you can see the game behind the panels and read the labels as
   the sticks move.

## Switch from demo to your controllers

### Assign the left and right panels

1. Connect your controllers. Click the Sim Control Overlay icon in the
   system tray if you minimized the dashboard.
2. If the demo is running, click **End demo** in the dashboard or press
   **F3**. The panels may disappear until you save your first assignments.
3. Click **Set up** or press **F2** to open **Controller setup**.
4. Choose the method that fits your setup.

   - **One controller** — Click **Detect** on the side you want. Press a
     button or move an axis firmly on that controller. Leave the other side empty.
   - **Two sticks (HOSAS)** — Click **Quick Setup**. When prompted, move
     the left stick first, then the right. Keep the other stick still each time.
   - **Stick and throttle (HOTAS) or pedals** — Click **Detect** on one
     side, then move only the device you want there. Repeat on the other
     side if needed. For example, move the throttle for the left panel
     and the stick for the right.

5. Check the device name and **Connected** status on each assigned side.
   Move one controller at a time. If the sides are reversed, click **Swap sides**.
6. Click **Save assignments** or press **Enter**. This updates the active
   profile and the overlay in OBS.

### Match each panel to its device

- **Stick** — To show button presses, check **Buttons** under the stick.
  If it's dim, click it to turn it on.
- **Throttle** — Click **Throttles** or press **T**. Under **Panel**, select
  the side assigned to the throttle. Under **Layout**, choose your model or
  a generic layout with the right number of levers. Click **Save live**.
- **Pedals** — Click **Pedals** or press **R**. Select the assigned side,
  choose a rudder layout with or without toe brakes and click **Save live**.

**Check the live feed in OBS.** The **DEMO** labels should be gone. Move each
control separately, then try them together. If the wrong lever or brake
moves, [check the axis settings](#check-throttle-and-pedal-axes).

## Change the layout in OBS

Keep **Combined** to move both panels together. To change the layout,
unlock the overlay in **Sources** by clicking its closed padlock.
Your controller assignments stay the same.

### Show just one controller

In **Sources**, right-click **Sim Control Overlay** and choose **Properties**.
Set **Show** to **Left panel** or **Right panel** to match the side you
assigned in the dashboard. Click **OK** and reposition the panel as needed.

### Place one panel on each side

![The Orbital theme with one simulated panel in each lower corner and the center left open.](docs/images/split.png)

1. Right-click **Sim Control Overlay** in **Sources**, choose **Properties**,
   set **Show** to **Left panel** and click **OK**.
2. Right-click that source, choose **Rename**, type `Flight controls left`
   and press **Enter**. Drag the panel to the left side of the preview.
3. Click **+** under **Sources**. In **Source Type**, select **Sim Control Overlay**.
   Leave **Make source visible** checked and click **Add a new Sim Control Overlay**.
   Each source now has its own **Show** setting.
4. Choose **Right panel** under **Show** and click **OK**. Rename this
   source `Flight controls right` and drag it to the right side.
5. Check that both sources are above the game in **Sources**. Resize
   each panel independently, then lock each one in place.

OBS remembers the placement. Next time, start the dashboard and open this
scene in OBS. Your sources will already be there.

## Customize the overlay

Press **F7** to open **Appearance**. You can choose a different theme for each hand.

![Classic, Alpine, Night Vector and Orbital display identical simulated stick positions and button presses.](docs/images/themes.png)

Use these shortcuts while the dashboard is active. Calibration and button
labels change what viewers see. Your game bindings and controller settings
stay the same.

| To do this | Press |
| --- | --- |
| Open controller setup | **F2** |
| Start or end the demo | **F3** |
| Choose a throttle or pedal layout | **T** for throttles, **R** for pedals |
| Label buttons and adjust timing | **M** |
| Change the appearance | **F7** |
| Calibrate a stick | **F8** |
| Manage profiles | **F9** |
| Pause or resume the overlay | **P** (OBS holds the last frame while paused) |

### Check throttle and pedal axes

1. Watch the dashboard as you move one lever or pedal at a time. Check
   the rudder and each toe brake separately.
2. If the wrong indicator moves, press **T** or **R** and select the
   correct panel. In **Live axis**, change **Auto** to the axis for that
   control. If the indicator moves backward, check **Flip**.
3. Click **Save live** and test again. To turn the panel back into a stick
   display, select **Joystick** under **Layout** and click **Save live**.

Generic throttle layouts support one to six levers. Percentages show how
far each lever has moved through its reported range. Engine power in the
game may differ. **Try demo** sends simulated movement to that panel in
OBS. Click **End demo** on the dashboard to return to live input.

<details>
<summary>Choose instruments, colors and themes</summary>

1. Under each stick, click the instruments you want to show or hide.
   **Compact** gives buttons one row. **Expanded** reserves two rows
   so the instruments stay still when several buttons light up. **+N**
   counts any additional active inputs that don't fit.
2. Press **F7** to open **Appearance**. Choose Classic, Alpine, Night Vector
   or Orbital for each side.
3. Adjust the colors, line thickness and indicator size. Clear a label to
   hide it. At 100% background transparency, the panel frame, labels and
   instruments remain visible in the OBS plugin.
4. Watch the preview in OBS as you edit. Choose **Save** to keep your
   appearance settings in the active profile or **Cancel** to undo the preview.

![Appearance with the Classic theme selected on both sides and separate controls for colors, labels, indicator size and transparency.](docs/images/appearance.png)

</details>

<details>
<summary>Label a button and make quick taps easier to see</summary>

1. Turn on **Buttons** for the stick you want to label.
2. Press **M** to open **Mapping**. This ends demo mode.
3. Select the stick, click **Press to bind**, then press a button or
   move the hat switch.
4. Enter a short **Action label** and choose a **Display mode**.

   | Mode | What viewers see |
   | --- | --- |
   | **While pressed** | The label stays visible while you hold the button. Even a quick tap shows for at least 90 ms from the press. |
   | **Timed pulse** | The label appears for a fixed duration starting when you press the button. |
   | **Toggle on each press** | Each press turns the label on or off. This can differ from the game. It resets on reconnect, profile load or restart. |
   | **Hide input** | The button entry stays hidden. The hat compass still shows direction. |

5. Click **Save mapping**. Press the button again and check the label in OBS.

**Give viewers more reading time.** For **While pressed**, clear **Use default**
and enter a delay in **After release (ms)**. For example, `500` keeps the
label visible for half a second after you let go. Click **Save mapping**.
An individual delay takes priority over the stick default, which takes
priority over the global delay. **Instant** skips the extra delay.
**Use default** restores the inherited setting.

**Give one button two labels.** Save Button 1 as **Trigger**. Select Button 1
again, choose Button 3 as the **Modifier**, enter **Boost** and save the
second mapping. Hold Button 3 before pressing Button 1 to show **Boost**.

![Mapping example with Button 1 set to Trigger, a 500 ms delay after release and Button 3 plus Button 1 mapped to Boost.](docs/images/mapping.png)

</details>

<details>
<summary>Calibrate a stick</summary>

1. Press **F8**, choose the stick and click **Start calibration**.
2. If you have a mini-stick, set it to analog mode. Release the spring-loaded
   controls and move the throttle to either end. Click **Capture center**.
3. Move each axis you want to calibrate through its full range. Release the
   stick, then click **Finish sweep**.
4. Check the readings. Repeat for the other stick if needed, then click
   **Save**.

</details>

<details>
<summary>Copy, share or back up a profile</summary>

Press **F9** to open **Profiles**.

- **Try a different setup.** Select a profile, enter an unused name and
  click **Duplicate**. The dashboard loads the copy so you can experiment.
- **Share a layout.** Click **Export active** to save a `.cvp` file with
  your appearance, layout and button mappings.
- **Import a layout.** Enter an unused name, click **Import as new** and
  select the `.cvp` file. The new profile keeps your local assignments and
  calibration. Check the button numbers on each side after importing.

For a full backup, close the dashboard and copy your profile folder.
Installed profiles are in `%LOCALAPPDATA%\SimControlOverlay`. Portable
profiles are beside `SimControlOverlay.exe`. Keep the INI files private
because they contain device paths.

</details>

## Troubleshooting

| What you see | What to check |
| --- | --- |
| **Sim Control Overlay** is missing from **Source Type** | Exit OBS and the dashboard. Rerun the installer with **OBS Studio plugin (all users)** selected or, for the ZIP, check the [plugin folder layout](QUICKSTART.md#if-something-goes-wrong). Restart the dashboard and OBS. |
| The source is listed but hidden behind the game | In **Sources**, make sure the overlay's eye icon is on. Drag the overlay above the game capture. |
| **Open Sim Control Overlay** appears in OBS | Launch the dashboard and keep it running. Minimize it to the tray when you want it out of the way. |
| The picture is frozen | Restore the dashboard. If it says **Output paused**, press **P** to resume. |
| One side is blank or says **Disconnected** | An unassigned panel is transparent. **Disconnected** means an assigned controller is unavailable. Reconnect it and press **F2** to check its assignment, especially if you changed USB ports. |
| The panels still say **DEMO** | Click **End demo** on the dashboard. Press **F2** to check your assignments and click **Save assignments**. |

**Can't install the plugin?** Use the [Window Capture instructions](QUICKSTART.md#if-something-goes-wrong).
The dashboard's **F4**, **F5** and **F6** keys control the separate capture
windows. For the OBS plugin, use **Properties → Show** in OBS.

**Updating?** Keep the dashboard and plugin on the same version. If the
installer manages the plugin, use the matching installer to update both
components together.

## What has been tested

Physical tests with two **VKB Gladiator NXT** sticks covered X/Y movement,
twist, buttons and simultaneous input. Throttle and pedal layouts were
tested with simulated inputs. A named layout tells you which controls the
panel displays. Axis order and direction can vary on real hardware.

The plugin was built and tested with **OBS Studio 33.0.3**. The
[test notes](TESTING.md) describe the installer and recording checks.

## Share feedback

[Read the feedback guide](FEEDBACK.md) and share your results in
[GitHub Issues](https://github.com/SideQuestMentality/sim-control-overlay/issues). Reports are public.

How long did it take to make your first recording? Did each panel match
what your hands were doing?

If you run into a problem, these details help me reproduce it.

- Your Sim Control Overlay, Windows and OBS versions.
- The package you used, your controller models and whether you were using
  demo or live input.
- What you did, what you expected and what happened.

Remove personal information from screenshots and keep raw profile files private.

## Why I built it

I used to stream a little. I don’t go live anymore, but I still remember
realizing I was having more fun tinkering with my setup and figuring out
how overlays worked than I was streaming.

I play everything from first-person shooters to flight and space sims.
For almost anything involving flight, I use two VKB Gladiator NXTs, one
left-handed and one right-handed. That’s a HOSAS setup, short for “hands
on stick and stick.” I use it in WARDOGS, Nuclear Option, Elite Dangerous,
Star Citizen and Microsoft Flight Simulator, among others.

I wanted someone watching a maneuver to be able to see what I did with
each hand. I had a hard time finding an input overlay that worked well
with both sticks, so I decided to build my own.

I came up with Sim Control Overlay, directed its design and tested it with
my controllers and OBS Studio. I used ChatGPT and Codex extensively to
write and revise code, develop tests, investigate bugs, and prepare the
documentation and demonstration materials.

I’m still testing and improving it. If you try it, I’d love to hear which
controllers you use, what worked and where you got stuck.

[Read the story behind the project](ABOUT.md)

## Building from source

[Download the source for v0.1.0-alpha.1](https://github.com/SideQuestMentality/sim-control-overlay/releases/download/v0.1.0-alpha.1/SimControlOverlay-v0.1.0-alpha.1-source.zip).
The [Windows build guide](BUILD.md) covers the dashboard and OBS plugin.
The [test guide](TESTING.md) explains how to run the checks and which
inputs are simulated.

## License and acknowledgments

Sim Control Overlay is free software under the [GNU General Public License,
version 2 or later](LICENSE.txt) (`GPL-2.0-or-later`). The same license
covers our original guides and app screenshots. Third-party game content
and trademarks remain subject to their owners' terms.

The native plugin uses OBS Studio's libobs API. The Windows installer uses
Inno Setup. See [third-party notices](NOTICES.md) for details.
