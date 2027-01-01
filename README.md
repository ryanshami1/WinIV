<p align="center">
  <img src="logo.png" alt="WinIV logo" width="160">
</p>

<h1 align="center">WinIV</h1>

<p align="center"><b>The easy way to explore GTA IV on your PC</b></p>

<p align="center"><a href="https://ryanshami1.github.io/WinIV/">Website</a> · <a href="https://github.com/ryanshami1/WinIV/releases/latest">Download</a> · <a href="https://github.com/ryanshami1/MacIV">MacIV for Mac</a></p>

A cutscene player, file browser and mod installer for Grand Theft Auto IV and its two episodes on Windows. It is [MacIV](https://github.com/ryanshami1/MacIV) written again in C++. It opens your own install and lets you

- **play the cutscenes in 3D**, with the original camera, characters, facial animation, sound and subtitles, or fly around with a free camera
- **see cutscenes in the city's light**, at the time and in the weather you choose
- **give anyone's part to someone else** in a cutscene
- **save clips and photos**: a piece of a cutscene as a video, or a 4K picture
- **walk and fly around Liberty City** with traffic, people, weather and time of day, and put in cars, people and objects (see [The city](#the-city))
- **make your own cutscenes** and save them as video
- **look through the missions** of all three stories and watch their cutscenes
- **play a mission or cutscene in the real game**, and **build your own missions** (see [Playing in the game](#playing-in-the-game))
- **tune cars and weapons, dress the player and listen to the radio** (see [Garage and radio](#garage-and-radio))
- **copy your saves and go back to them, look through Niko's phone, and watch TV, the comedy club and the cabaret** (see [Saves, phone and TV](#saves-phone-and-tv))
- **visit the game's websites, and make your own** (see [tw@ and your own website](#tw-and-your-own-website))
- **browse every archive** (IMG and RPF) and search all the files
- **preview** models, textures, animations, sound banks, music and speech, text tables and data files
- **install mods** from folders, `.zip`, `.rar`, `.7z` and OpenIV `.oiv` packages, with an undo for everything (see [Mod support](#mod-support))
- **edit** the archives: replace, add and remove files, change textures, game text and data files
- **put in your own things**: 3D models, sounds and animations, and paint right on a model (see [Making your own things](#making-your-own-things))
- **change the city**: move buildings and objects, and set its traffic, people and light
- **read the game's scripts** and see its collision shapes
- **make mods**: pack your changes into one `.oiv` file, and compare what any mod changes
- **save** raw files, textures (PNG), models (OBJ), movements (BVH) and sounds (WAV)

![A street in Liberty City at night in WinIV](docs/night.webp)

| | |
|---|---|
| ![A cutscene playing with subtitles](docs/cutscene-1.webp) | ![The start page](docs/start.webp) |
| ![All the radio stations](docs/radio.webp) | ![A gun from the game in 3D](docs/files-gun.webp) |
| ![Changing what a weapon does](docs/weapon.webp) | ![Dressing Niko](docs/clothes.webp) |

All of these are WinIV on a Windows PC, showing the real game.

WinIV only reads the game until you install a mod or change something yourself. It asks before the first change.

**Contents:** [Requirements](#requirements) · [Setting up](#setting-up) · [Keys](#keys) · [Cutscenes](#cutscenes) · [The city](#the-city) · [Garage and radio](#garage-and-radio) · [Saves, phone and TV](#saves-phone-and-tv) · [tw@](#tw-and-your-own-website) · [Playing in the game](#playing-in-the-game) · [Mod support](#mod-support) · [Making your own things](#making-your-own-things) · [What doesn't work](#what-doesnt-work) · [Build it yourself](#build-it-yourself)

## Requirements

- a 64-bit PC with Windows 10 or 11
- your own copy of Grand Theft Auto IV, version 1.0.8.0. It has been tried with The Complete Edition; other versions haven't.

No game files are included here. The archive key isn't included either: WinIV finds it inside your own `GTAIV.exe`.

## Setting up

### 1. Downgrade the game to 1.0.8.0

Steam and the Rockstar Games Launcher give you a newer version. Zolika's zip puts the older one back. To see which one you have, right-click `GTAIV.exe`, choose *Properties* and look under *Details*. If it is 1.0.8.0 already, skip this step.

1. On [Zolika's downgrade page](https://zolika1351.pages.dev/mods/ivside/downgrading), go to *Manual method* and press *Download the downgrade archive* (not the 1.0.7.0 one further down).
2. Unpack the zip.
3. Open the game folder: the one with `GTAIV.exe` in it.
4. Copy everything from the unpacked folder into the game folder and replace the files there. Then follow what the page says about `vcredist_x86.exe`.
5. Don't let Steam update or verify the game afterwards, or do this step again.

### 2. Open WinIV

1. Download WinIV from [Releases](https://github.com/ryanshami1/WinIV/releases/latest) and unpack it where you like. There is nothing to install.
2. Open `WinIV.exe`. WinIV is new and isn't signed with a paid certificate, so Windows may warn you that it doesn't know it. If you'd rather not run it, you can read the source and [build it yourself](#build-it-yourself).

It looks for the game in Steam's and Rockstar's usual folders. If yours is somewhere else, choose the folder that has `GTAIV.exe` in it.

## Keys

| key | in a cutscene | in the city |
|---|---|---|
| space | play or pause | jump, or play your own scene |
| left, right | 5 seconds back or forward | |
| C | scene camera or free camera | |
| G | | walk or fly |
| W A S D | move the free camera | walk or fly |
| Q, E | free camera down or up | fly down or up |
| shift | faster | faster |
| drag | look around | look around |
| wheel | zoom | flying speed |
| P | take a photo | take a photo |
| F | full screen | full screen |
| T | | traffic and people on or off |
| M | | sound on or off |
| R | | turn what you picked |
| delete | | remove what you picked |
| Z | | undo |
| esc | leave full screen | let go, or leave full screen |

## Cutscenes

- **Light and weather:** the game's files don't say when a scene plays, so choose the time and weather yourself.
- **Who plays whom:** press *people*, or click someone, to give their part to somebody else. It stays that way in this scene, in its photos and in its videos. The game isn't changed.
- **Save a clip:** press *clip starts here* and *ends here*, then *save clip*. *Save video* takes the whole scene. Both make an `.mp4` in 1080p with sound.
- **Photo:** saves the picture you see as a PNG in 4K.

## The city

The whole of Liberty City, with the traffic, people, trains, planes and boats the game gives it.

- **Add things:** pick a car, person, object or effect on the left and click where it goes. Drag to move it.
- **Cars** drive by themselves. To choose the way, pick *my path* and click points on the road. End near the start and the car goes round and round. *Parked* keeps it where it is.
- **Helicopters and planes** can fly by themselves or over the places you click.
- **People** can walk, sit, wave and do all of the game's other *moves*.
- **Limbs:** press *limbs* to pose a person. Drag a dot to move that limb, use the wheel to twist it.

### Changing the city

Choose *map*. Click a building or an object and drag it, turn it, copy it or take it away, or put in others, also your own 3D models. The game changes only when you press *put it in the game*, and you can take it out again. The walls you bump into stay where a building was.

*Life* has sliders for traffic, parked cars, people and light. The light changes in the picture right away; how full the streets get only shows in the game.

### Making a cutscene

1. Set up the people and cars, then choose *scenes* and *new scene*.
2. Move the time, then drag someone to where they should be by then. They get there by themselves.
3. Change what someone does, or pose them, at any moment. Each change becomes a mark you can drag or delete.
4. Move the view and press *camera here*. The film cuts to it, or glides there if you choose *glide here*.
5. Choose *sounds* to put one at this moment: what the characters say, voices, effects, places, radio, or your own files. Whoever is selected says it.
6. *Save video* makes an `.mp4` with everything you hear.

## Garage and radio

- **Cars:** set a car's top speed, power, brakes, grip, weight, steering, springs, ride height and how much damage it takes, or use a ready-made tuning. *Put all changed cars in the game* makes them drive like that in the real game.
- **Weapons:** change the damage, range, firing speed, magazine, ammunition, reloading, accuracy and push. Everyone in the city who carries the weapon gets the change too.
- **Clothes:** dress Niko, Johnny or Luis. They wear it in WinIV's city and in your own scenes; the game itself keeps its own clothes.
- **Radio:** choose a station from your own game and keep listening on every page. Hosts, adverts and news come between the songs. The news follows your own story, as far as your newest GTA IV save.

Cars and weapons have a *back to normal*, and you can take the changes out of the game.

## Saves, phone and TV

- **Saves:** see each of your saved games. Copy one, give the copy a name, and go back to it whenever you like. The save in that slot is copied first, so nothing gets lost. WinIV can also copy new saves by itself. Quit the game before you go back to a save.
- **Change a save:** set your cash, open the islands, open the safehouses and mark missions as completed. The save is copied before it is changed. If you open Alderney early, the game may close it again when the story opens Algonquin, until the story gets there.
- **Phone:** Niko's phone with the text messages, people and settings from your GTA IV save. Choose *everything in the game* for every text, ringtone and theme. Click its keys, or use the arrows, Enter, Escape and the numbers. What you change on it isn't written to your save.
- **TV:** the channels of GTA IV and both episodes.
- **Live on stage:** the Split Sides comedy club and the Perestroika cabaret. Watch one show or the whole evening.

## tw@ and your own website

Sit down at an internet café. The game's websites are laid out from your own game's files, with their scripts and sounds. The emails come from your newest save. Nothing you click changes the save, and nothing comes from the real internet.

To make your own website, press *make a website*, or build one on `www.websitebuilder.com` at the café. Put together headings, text, pictures and links.

- **Put it in the game** installs it like a mod. In the game, sit down at a tw@ café, click the address bar and type your address.
- **Send it in** saves it as a zip file for the [tw@ website](https://ryanshami1.github.io/twat/). It goes online there once it has been approved.

## Playing in the game

On Windows the real game runs by itself, so WinIV needs nothing else for this. It puts the mission at the start of a **new game**.

1. On the missions page, pick a mission and press *play it in the game*. A cutscene has the same button, and *play here in the game* in the city takes you to that spot with the things you placed nearby.
2. Press *start the game*. If your game has an ASI loader, which FusionFix brings, the mission begins by itself. Otherwise, and for the two episodes, begin a new game in the menu.
3. When you are done, quit the game and press *take it out*. Until then the game goes to the mission every time you start it. Afterwards it begins as it always did.

Your saves stay as they are unless you save over them in the game, so copy the ones you care about first. Because a mission starts from a new game, some weapons, calls or places may be missing.

### Making a mission

1. In the city, choose *missions* and *new mission*.
2. Press *choose the start* and click where the player begins.
3. Add people, cars and objects. Click a person to make them an enemy, give them a weapon, or have the mission fail if they die.
4. Add goals: go to a place, take out one person or every enemy, get in a car, drive it somewhere, wreck it, pick up an object, bring someone along, stay alive for a while, or lose the police. Each has a line that the game shows the player, and can have a time limit.
5. Press *play it in the game*. *Share* saves a small `.macivmission` file with no game files in it. It opens in WinIV and in MacIV.

## Mod support

Use a button on the mods page, or drop the mod on the window. WinIV works out where each file goes and shows you the list before it changes anything. Quit the game first.

| mod | |
|---|---|
| folder, `.zip`, `.rar`, `.7z` or single files | yes |
| OpenIV package (`.oiv`) | yes, also steps that change lines of a text or XML file |
| models, textures, animations and sounds in the game's own format | yes |
| files inside IMG and RPF archives | replace, add and remove |
| plugins (`.asi`, `.dll`) | yes, but they are programs that run with the game. WinIV points them out; only install the ones you trust. |
| mods for the Xbox 360 or PlayStation 3 version | no |

Every change is listed. Switch it off and on, move it up or down, compare it with the original, or take it out. When two mods change the same file, the higher one wins. **Restore everything** puts the original files back.

The originals are kept in `%APPDATA%\WinIV\Backups`. Don't delete that folder while mods are installed. Your scenes, missions, websites and copied saves are in `%APPDATA%\WinIV` too.

## Making your own things

Open a file on the files page:

- **3D models:** put an `.obj` or `.stl` from Blender or another program into one of the game's models. You see it before it goes in.
- **Paint:** press *paint* on a model and paint on it, or put pictures on it.
- **Textures:** pick a picture to put in place of one, or add new ones.
- **Sounds:** replace a sound with a WAV, MP3, M4A, WMA or FLAC file.
- **Animations:** replace a movement with a `.bvh` file, or with one you posed in the city.
- **Game text and data files:** search for a line and write your own, or edit files such as `handling.dat` as text.
- **Make a mod:** on the mods page, pack your changes into one `.oiv` file that WinIV, MacIV and OpenIV can install. It holds the files you changed, so share only what you are allowed to.

## What doesn't work

- **Not tried in the real game on Windows yet:** websites you made. A mission that begins by itself has been played, and so has a save with its islands opened and missions marked as completed. Every page has been opened with a real game on a PC, and installing and undoing mods is tested on a copy of the game.
- Files that FusionFix brings in its own archives aren't shown.
- Scripts and collision can be looked at, not changed.
- A building you move leaves its walls behind, and your own models can be walked through.
- There is no physics in WinIV's city: nobody falls over or gets hurt.
- The faces of people you swap into a cutscene can stay still.
- MacIV's Garry's Mod models and i4, its iPhone and iPad app, aren't part of WinIV.
- Verifying or updating the game in Steam also takes the mods out, and undoes the downgrade to 1.0.8.0.

## Build it yourself

You need Visual Studio 2022 with C++ and CMake.

```
cmake -B build -A x64
cmake --build build --config Release
```

That makes `build\Release\WinIV.exe`.

### Checks

They are built along with WinIV, next to it. Except for the first, they take your game folder: `winiv-check "<game folder>"`. Only `winiv-modcheck`, and `winiv-questcheck` with `--install`, write into a game folder, so **give those a copy**.

| check | what it does |
|---|---|
| `winiv-selfcheck` | tries packing, pictures, text and package steps; needs no game |
| `winiv-check` | looks over a game folder and says what it found |
| `winiv-editcheck` | makes changed versions of the game's files in memory and reads them back |
| `winiv-modelcheck` | writes models as OBJ, puts them back in and compares |
| `winiv-animcheck` | plays the animations and puts movements into copies in memory |
| `winiv-cutcheck` | reads the cutscenes and plays a few without drawing |
| `winiv-citycheck` | looks at the streets, neighbourhoods and ground |
| `winiv-fxcheck` | plays every effect and the rain |
| `winiv-makecheck` | puts things in the city and makes a small scene |
| `winiv-hearcheck` | reads every sound name and listens to the city |
| `winiv-climatecheck` | tries the traffic, people and light sliders |
| `winiv-buildcheck` | tries the map editor on the real city |
| `winiv-garagecheck` | tries changes to cars, weapons and clothes |
| `winiv-radiocheck` | checks that a station plays on by itself |
| `winiv-savecheck` | changes and restores copies of your saves; takes the folder with them as well |
| `winiv-phonecheck` | presses its way through Niko's phone |
| `winiv-tvcheck` | checks every channel's sound and picture |
| `winiv-webcheck` | opens every page of the game's internet |
| `winiv-sitecheck` | makes websites and reads them back; takes an empty folder as well |
| `winiv-questcheck` | looks through the missions and makes one with every goal |
| `winiv-modcheck` | installs, switches, orders and removes mods; takes a **copy** of the game and an empty folder |

## Thanks

The names of the game's script commands come from [iv-sdk](https://github.com/zolika1351/iv-sdk) by Zolika1351, who also made the downgrade zip.

## Not affiliated

This is a fan project with no connection to Microsoft, Rockstar Games, Take-Two Interactive or OpenIV. Grand Theft Auto is a trademark of Take-Two Interactive.
