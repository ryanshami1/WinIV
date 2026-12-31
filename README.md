# WinIV

[MacIV](https://github.com/ryanshami1/MacIV) for Windows, written in C++. It opens your own copy of Grand Theft Auto IV (1.0.8.0). [Website](https://ryanshami1.github.io/WinIV/)

**It isn't finished, and there's no download yet.** It comes out together with MacIV 1.0.

What is there so far:

- every file in the game's archives, with search
- a 3D viewer for models and collision, pictures, text, scripts, sounds and music
- saving files, PNG pictures, OBJ models and WAV sounds
- changing things: textures, game text and data files, your own 3D models and sounds, and painting straight on a model
- watching animations and putting your own in
- playing the cutscenes in 3D with their sound, subtitles and the city around them, at any time and in any weather, with a free camera, photos and saving as video, with anyone you like in anyone's part
- the living city to walk and fly around in, with traffic, people, trains, planes, weather and its sounds
- making your own scenes there with cars, people, sounds and subtitles, and saving them as video
- sliders for traffic, people and light, and a map editor to move buildings, take them away and put in your own
- a garage: tune how cars drive and what weapons do, and dress Niko, Johnny and Luis
- the radio, with every station, its songs, hosts, adverts and news
- saved games: copies to come back to, and changing cash, islands, safehouses and the story
- installing mods, switching them on and off, putting them in order, comparing, and taking them back out

It has been checked against a real game's files on a Mac, but not used with a real game on Windows yet. [PLAN.md](PLAN.md) has what comes next.

## Build it yourself

You need Visual Studio 2022 with C++ and CMake.

```
cmake -B build -A x64
cmake --build build --config Release
```

No game files or keys are in here. WinIV finds the archive key in your own `GTAIV.exe`.

A fan project with no connection to Microsoft, Rockstar Games, Take-Two Interactive or OpenIV. Grand Theft Auto is a trademark of Take-Two Interactive.
