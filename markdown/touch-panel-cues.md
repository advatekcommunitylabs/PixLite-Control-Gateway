# Arrange pages and cues

Start with a small set of clearly named buttons. A venue worker should be able
to find the normal lighting and return to it without opening settings.

## Create a cue

1. Open **Panel pages** and choose or add a page.
2. Add a cue and give it a short label.
3. Choose a scene, playlist, fixed color, **Blank outputs** or **Return to Live**.
4. Choose the controller or group it should affect.
5. Select the lighting file for each controller, or set the cue's color.
6. Check **Draft preview**, then choose **Save changes**.

You can create and preview cues before connecting a PixLite. If a scan finds
nothing, choose **Panel pages**, then **Add cue**. Keep the editor open and use
**Configure PixLites** in the cue editor to add and save a controller.
Unassigned cues stay in the open draft until you assign a playback target
and save them to the panel.

You can also edit cues locally under **More > Admin settings > Configure cues**,
using the local admin code (factory default **000000**, unless changed).

![Web page editor showing cue configuration.](../assets/guide/web-pages.png)

## Set up a wall switch

In **Panel pages**, select a cue with a scene or playlist from one PixLite's
catalogue. Choose **Create On/Off home page**, check the draft preview and
save. The new **Lights** page opens first on the panel. **On** loops that
scene or playlist and **Off** blanks the selected controller's output.
The original cue and other pages stay available. If a catalogue refresh
confirms the program is missing, **On** is hidden and **Off** stays in place.

Lights shows the selected PixLite's current playback below the buttons.
It clears the last program name if the readback expires and shows when the
controller is offline. If the PixLite reports that the requested file is
missing, check the controller's microSD card and the saved On cue. A missing
scene inside a playlist is reported separately.

For lighting that should start after a power cut, configure a startup trigger
in the PixLite's SHOWTime **Triggers** page and select the same scene or
playlist from its microSD card. Test by restarting the controller with the
panel disconnected. The controller runs the trigger independently, and the
Touch Panel boots to **Lights** without sending an output command.
[Advatek SHOWTime](https://www.advateklighting.com/en-us/software/showtime)

## Hide unused choices

Open **Visibility** to show or hide commands, cue buttons, scenes and playlists.
Hidden items can be shown again later.

Choose **Show all scenes** to include the controller's scenes in **Output controls**.
This fills the Scenes list without creating cue buttons. Deleted files disappear
after a successful complete refresh; a failed read must not remove media as if
it were deleted. Update any cue whose file has actually been removed.

## Choose the panel pages

- Enable **Color** in **Display** if staff need to choose colors.
- Enable **Power & fuses** in **Panel pages** for supported powered A-Series controllers.
- **Devices** appears automatically when more than one controller is configured.

## Confirm a touchscreen tap

Open **Panel pages**, choose a cue and select **Confirm touchscreen taps** if you want a prompt. Save the change. New cues run immediately by default. An existing panel cue that required review keeps its prompt until you change it.

This setting applies only to taps on that cue. OSC still runs when the touchscreen is locked. Restrict the configured sender to a trusted device. To return to live input, create a **Return to Live** cue.

The Gateway holds up to 32 cues. A save can be refused when the recovery firmware cannot read the new setting. Keep the previous setup and check both firmware slots before trying again.

## Check before handing over

- Use short, recognizable labels.
- Check each cue's controller, group and lighting file.
- Hide controls the venue does not need.
- Test each cue that needs a touchscreen prompt. Check automated inputs separately.
- Make the normal lighting and **Return to Live** easy to find.

Next: [Everyday operation](operation.md).
