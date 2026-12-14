<p align="center"> <img src="./overhead/web_header.gif" alt="MissionForce: CyberStorm Logo"> </p>

<h1 align="center">CyberStorm Community Patch v1.3</h1>
<p align="center"> <strong>Version 1.3 (Technical Demo)</strong> </p>

While the project is technically playable, the current build is primarily intended for technical testing, development, and community feedback rather than a fully polished release.

Version 1.3 continues to refine the original CyberStorm experience, addressing longstanding issues while introducing new options and improvements.


<img width="640" height="480" alt="Balance Mods" src="./overhead/balance.png" />
<img width="640" height="480" alt="Quality Mods" src="./overhead/quality.png" />
<img width="640" height="480" alt="Tweak Mods" src="./overhead/tweaks.png" />
<img width="640" height="480" alt="Saver Mods" src="./overhead/savers.png" />

# Balance Changes

This lets players *bulk* modify game stats. If unchecked, the game will use V1.1 settings defined in the folder `\community\originals`. If an option is checked, then it uses the stats found within `\community\`.

V1.2 was a community balance mod that made the game harder by changing balances to Cybrid enemies. V1.2 applies both Cybrid loadouts and buildings, so those settings will be unchecked when playing V1.2.

# Tweaks

### Damage on Misses

Weapons besides blast or missiles would *miss* even if the weapon landed on an occupied hex. This option permits friendly fire in both directions.

### Rotate Using Battery

This allows HERCs to rotate their facing using battery power after movement power is spent.

### Persistent Wrecks

The base game visually clears wrecked HERCs and buildings at the start of a new turn. This will keep the wreckage turn over turn.

If a second unit dies on the same tile, then only the older wreck will stay. There is an exception to prevent Verminus wreckages from blocking a larger wreck sprite.

### No Return Fire Bait

The base game has an exploit. Cybrids have an opportunity to return fire when a unit is moved within range and if the Cybrid is receiving fire.

The base game did not check if a weapon was actually fired, only if a weapon fire was requested. Players can use a recharging weapon to control Cybrid facings without the cost of shooting a weapon.

Return fire becomes eligible only when a weapon is truly fired.

### Stop When Shot

The base game lets the player move units by chaining multiple hexes into a pathway. Once movement began, the player committed to that action.

Receiving reaction fire on any movement hex would not cancel the remaining movement still in the queue.

This option will stop the unit's movement if it receives any reaction fire during its journey. By halting the moving unit, it allows the player to reassess the situation and avoid a suicide order commitment.

### Sensor Amp Always +1

The planet Charon forces sensors to operate at 0% (minimal sensor range is 3 hexes). HERCs equipped with Sensor Amps would receive no benefit under the base game.

This setting will extend the hex range at a minimum of 1 hex per Amp unit equipped, even when on Charon. A Sensor Amp at 0% condition will not provide a benefit.

### Shields Forward Bias

Spawned units start at equalized shields (50%), and the keyboard shortcut `-` would set shields forward (100%).

At 50%, units are susceptible to frontal attacks, and at 100%, they are susceptible to side attacks.

The slider lets players set a new value for "Shields Forward," reducing time spent in the Shields menu.

**Apply Bias on Landing:** When enabled, spawned player units will use "Shields Forward" instead of the default behavior of equalized shields.

# Quality of Life

### About Box

Updated Help → About menu. This lets players know that they are on V1.3 Community Patch without delaying the start of the game or requiring a launcher.

### Minimal Movement Cost

New mini-map mode to show the movement cost each hex has.

### Windows 11 File Dialog

Saving and loading the game will use modern Windows shell options.

### Varied Mission Seeds

The base game has a bug where generated missions would all use the same OS uptime in milliseconds (that timer only ticks about every 15 ms).

As computers became faster, this no longer operates as a unique seed.

This option applies a better mixing method, ensuring not all missions are the same.

### Points to Next Rank

The base game uses points to issue promotions, with key promotions gated behind elite missions.

This is not explained within the game and can cause players to either under- or over-grind.

The in-game HERC Command Center will now tell players what remains for their next promotion.

The mission selection screen will also inform the player how many points this mission is worth:
- 1 point for mining missions.
- 3 points for military missions.

This setting is visual and makes no changes or balances to points.

### How Partly Seen Bases

The base game checks Cybrid building visibility by its center tile. Buildings would not be visible to the player until the center tile was revealed.

The player could manually ground-target a visible occupied hex.

This option will display buildings if any part of the building becomes visible to the player.

### Bio Room Single Press

The base game has an audio bug within the Bioderm Facility.

Pressing and holding the mouse button on an interaction will loop its sound until the animation completes.

This option prevents that issue by only starting the audio on the first press.

### Bioderm Community Names

Newly created Bioderms spawn with the donor's name. Duplicate Bioderms spawn with a name in the `X` format.

Deeper into a save file, a player can fatigue from renaming each Bioderm.

This mod randomly applies names found within `\community\names.csv`.

To populate it and to act as a type of credits screen, members of the community names were added.

### Expand OST

The base game has few and short music files when on the battle screen.

With this option enabled, the battle screen will shuffle in additional `.ogg` files located within the folder `\community\music\`.

### Minimap Default View

This dropdown will persist a *default* mini-map mode across battles and quitting the game.

Players appear to have a preference, but it is fatiguing to keep reapplying it.

### Help Documents

Without a physical manual, two options are available to the player:
- **Online:** Website.
- **Offline:** PDF.

This dropdown determines which version in-game menus open.

Both options respect the page being opened using the document `\community\help.csv`.

# Time Savers

### Simple HERC Bay

The game offers a few *default* loadouts for the player, but they are quickly obsoleted.

Worse, when the player loads a `.hrc` file, it will appear at the bottom of the list. Late game, the player must scroll to see the newly added preset.

Removing the game-defined custom HERCs clears up this clutter.

### Skip Load Confirmations

The game has a confirmation popup that a save was successfully loaded.

This option removes that confirmation.

### Skip Promotion Videos

When enabled, promotion videos (unlocked HERCs and Bioderms) are skipped.

Beating the game will still show the final video sequence.

### Skip HERC Base Animations

When enabled, this option skips transitionary animations.

### Direct Exit

V1.1 adds a promotional message for Cyberstorm 2 when the player goes to quit.

This option lets the player quit without a mandatory pause.

### HERC Bay Save Button

In-game button to allow the player to save their selected HERC to a `.hrc` file.

### HERC Bay Previous/Next

On the battle screen, there are visual buttons to cycle units along with the hotkeys `<` and `>`.

This option adds the GUI battle buttons onto the HERC Upgrade Menu.

### Mouse Side Button Cycling

Modern computer mice have buttons for forward and backwards.

When enabled, players can use those physical mouse buttons to cycle context (battle screen, HERC Bay, Bioderm Facility).

### HERC Bay Load Button

In-game load button is displayed on the Purchase HERC screen to load a `.hrc` preset.

### HERC Bay Sell Opens Next

When a HERC is sold, the screen returns to "Manage HERCs."

This option stays on the HERC Upgrade Menu but advances to the next unsold HERC.

When the last HERC is sold, the screen returns to "Manage HERCs" as normal.

### HERC Base Save Button

Adds a button for the player to save their career `.cbs` from the HERC Base screen.

### General Menu Load Career

In the base game, the player must first select Single Player to load a career `.cbs`.

This option moves the option onto the first screen (General Menu).

### HERC Save Default Name

When trying to save `.hrc`, it opens the Windows shell without a preset/default file name.

This option sets the filename into the `"## Name"` format.

- `##` represents the HERC required tech level.

The game does not permit loading a `.hrc` file that is more advanced than the player's current promotion.

### Career Save Default Name

When trying to save `.cbs` (outside of combat), it opens the Windows shell without a preset/default file name.

This option sets the filename into the `"## ### Rank"` format.

- The first two digits represent the save file promotion level.
- The second number represents how many months have elapsed in the career.

### Battle Save Default Name

When trying to save `.cbs` (in combat), it opens the Windows shell without a preset/default file name.

This option sets the filename into the `"## ### Rank Planet ##"` format.

- The first two digits represent the save file promotion level.
- The second number represents how many months have elapsed in the career.
- The final two digits represent the battle turn number.

### HERC Save Adds to Buy List

When the player is offered the option to save their HERC preset `.cbs`, the preset will be silently made available for purchase without requiring the player to explicitly load the `.cbs` files.

If the player just saved a HERC, it is very likely they intend to purchase a fleet of this make/model/loadout, and this option speeds that up.

### HERC Base Quick Repair

Adds a GUI button to let the player quickly repair HERCs and Bioderms.

This saves time by avoiding the need to enter the HERC Bay and Bioderm Facility after each battle.

### HERC Base Auto Link

Adds a GUI button to unlink all Bioderms, then activates the base game's Bioderm Facility "Autolink" option.

This lets players skip entering the Bioderm Facility after bulk refactoring within the HERC Bay.