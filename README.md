[![Linux](https://github.com/Scorbutics/ska/actions/workflows/linux.yml/badge.svg)](https://github.com/Scorbutics/ska/actions/workflows/linux.yml)

# ska engine
ska engine, a light and basic 2D engine to build simple games.

ska uses **SDL3** (3.4 or later), with **SDL3_image**, **SDL3_ttf**, **SDL3_mixer**, all under _zlib_ license. Their headers are in `external/SDL3`, the libraries are loaded at run time (`libSDL3`, `libSDL3_image`, `libSDL3_ttf`, `libSDL3_mixer`). On Linux : `apt install libsdl3-dev libsdl3-image-dev libsdl3-ttf-dev` ; when SDL3_mixer is not installed, the build makes it from its sources (in the `lib` directory of the build).

The renderer uses the `gpu` render driver of SDL3 when it can (Vulkan, Metal, Direct3D 12), else the best other one ; the environment variable `SDL_RENDER_DRIVER` chooses another one.

For the physics, ska uses **Chipmunk2D** under the _MIT_ license.

A drawing stretched keeps its pixels sharp with `RenderEffect::pixelArt` (else it is smoothed : the transparent pixels and, in a tileset, the neighbour tiles show as thin lines at the edges).

# Shaders
Fragment shaders run on the drawings (`RenderEffect::shader`, ex: a sprite of an entity with `GraphicComponent::effect`) or on the whole screen (`Renderer::setScreenShader`, post-processing). They need the `gpu` render driver of SDL3 : with another one, the drawings are done without them (a warning is logged).

* Written in GLSL (`#version 450`), compiled to SPIR-V during the build : `ska_compile_shaders(<target> OUTPUT_DIRECTORY <dir> SOURCES <file.frag>...)` (`cmake/SkaShaders.cmake`, needs `glslangValidator`). Metal and Direct3D 12 builds need the shaders compiled with SDL_shadercross (`.frag.msl`, `.frag.dxil`).
* A shader receives the color of the drawing (`layout(location = 0) in vec4`), its texture coordinates (`location = 1`, `vec2`), the texture (`layout(set = 2, binding = 0) uniform sampler2D`) and its uniforms (`layout(set = 3, binding = 0) uniform`, given with `Shader::setUniforms`, or for one drawing with `RenderEffect::shaderParameters`).
* `ska::Shader shader{ "Shaders/name", true }` loads `Shaders/name.frag.spv` (true : it has uniforms) the first time it is drawn.
* The web (WebGL, no `gpu` driver) : `ska_compile_shaders` converts each shader to GLSL ES 1.00 (`Shaders/name.frag.es`, `cmake/SkaShaderEs.cmake` : the varyings, `gl_FragColor`, `texture2D`, a uniform per member of the block, `u_textureSize` for `textureSize`), the renderer draws the world (`Renderer::setWorldShader`) and the screen (`setScreenShader`) through it with WebGL (`SDLRenderer::drawThroughWeb`, between two flushes of SDL) ; the shaders of single drawings are not drawn there. Uniforms : `float`, `vec2`, `vec3`, `vec4`, `int` (std140).

# Maps and tilesets
A map (`ska::TileWorld`) is layers of blocks, each block a cell of the tileset of the map (`<tileset>.png`). A large world is a grid of such maps, its chunks, each with its tileset (`TileWorld::reset`, then `addChunk` and `removeChunk` while it is played): the blocks, the collisions (`getCollisionProfile`: a block of a chunk that is not there is solid), the events and the drawing are those of the whole world. Three images give the cells of the tileset their properties (`TilesetLoaderImage`), a pixel per cell :

* `<tileset>.png.col` : the collisions. White and light gray (`0xAA`) are walked on, black and dark gray (`0x46`) block ; the grays are animated (4 frames, down the tileset).
* `<tileset>.png.mask` (optional) : the solid parts of the blocking cells, 4 x 4 pixels a cell (`Tile::mask`, white : a solid quarter of a quarter of the block). The walls are made of these parts (`GenerateFilledTileMap`) : a rim along the edge of a block, a trunk in its middle, the foliage of a tree (no solid part : walked behind). A block can be stood on when the middle of its lower half is free (`CollisionProfile::collide`, `StandCells`). Without the file, a blocking cell is solid all over.
* `<tileset>.png.prop` : the properties. Its red is a bit mask (`TileProperties::bitMask` : 1 water, the game gives a meaning to the other bits) ; its green is the depth of the cell (`TileProperties::base`) : 0, a flat tile (a ground, a carpet : drawn under every character) ; n + 1, a tile standing with the base of its object n blocks lower (a sign : 1 ; the lantern of a lamp on its post : 2 ; the roof of a building of 5 rows : 5).
* The drawing order (`LayerDepthRenderable`) : the flat tiles of each layer first, then the standing tiles sorted with the sprites by their ground line : a tile at the base line of its object (the middle of the block it stands on, `TileWorldLoaderAggregate`'s priority), a sprite at the bottom of its hitbox (its feet ; without a hitbox, the bottom of the sprite : `GraphicSystem`). So a character behind an object, whatever its height, is hidden by it, in front of it is drawn over it. In the layers after the fixed ones (`TileWorldLoaderAggregate`), a tile with no depth stands on its own block (the tilesets with no depth in their properties).
* The pictures of the ground (`GroundPictures`) : a floor too large or too varied to be tiles. The file `ground.txt` of the map, beside its layers, a picture a line, `x y image` (the block of its corner) : drawn over the flat tiles of the first layer, under those of the others, so the walls hide it. What a game draws on it (a light, a mark) : at `TileWorldLoaderAggregate::GroundEffectsPriority`.

# Scripting
Games are scripted with [skalang](https://github.com/Scorbutics/skalang) (`.miniska` scripts), built with the engine (`external/skalang`).

* A script declares a `run` function, called with the script arguments : `run = function(args: string[]) do ... end`
* Scripts are started by the script triggers of the engine (map events, tiles, characters : `ScriptRefreshSystem`), through the `ScriptRunner` interface. The `ska_scripting` module provides the runner : the script VM (`ScriptVM`).
* A script waits without blocking the game : a native function suspends it (ex : `Engine.wait(500)`, a movement, a message) and the VM resumes it when the action is over. All the scripts share their modules (a module is run once).
* Engine functions : `Engine = import "bind:ska.engine"` (`ska_scripting/src/scripts/ska.engine.miniska`). The skalang standard library modules are available too (`bind:std.native.io.log`, `bind:std.native.math`). A game adds its own functions (modules based on `lang::Module`, with a script template deployed in the `std` directory next to the executables).
* Entities are given to the scripts as `int` handles (`EntityHandles`) : the handle of a removed entity is not valid anymore (using it is an error, `Engine.exists(entity)` tests it), even when the engine reuses its id. The game modules convert their entity parameters with the same `EntityHandles`.
* Synchronous calls : the engine asks a script for a value with `vm.call<long>("file.miniska", "function", { arguments })` (ex : a formula, a decision). The arguments and the returned type are checked against the function type. The function cannot wait, and the engine calls it between the script steps.
* Hooks : a script registers a function called at each engine event, with the entity concerned : `Engine.on("event", function(entity: int) do ... end)` (returns a hook id for `Engine.removeHook`). The game declares its events (`vm.declareEvent`) and emits them (`engineModule.emit(event, entity)`). A hook runs as a script : it can wait. Emitted during a script step, the hooks start after it.
* Static check : a game checks its scripts during its build with `skalang_check_scripts` (skalang `cmake/SkalangCheck.cmake`), giving `${SKA_SCRIPT_TEMPLATES_DIR}` and its own templates as `BIND_DIRECTORIES`. The scripts are compiled (syntax, types, calls of the bound functions) without running them.

Module boundaries, checked at each build (`cmake/CheckBoundaries.cmake`) : the engine modules know nothing about the scripting (they only use `ScriptRunner`), and `ska_scripting` only depends on `ska_core`.

# Made with ska engine (by me, for now...)
Pokémon Smash & Dash - long term fan game of a Pokémon with real time battles
![Smash and Dash](http://www.coldragon.fr/scorbutics/data/upload/spore_ville_smash_and_dash.png)

https://github.com/Scorbutics/SmashAndDash

Point of attraction - created during 48 secret september 2017 jam
![Point of attraction](https://img.itch.zone/aW1hZ2UvMTc0NTk5LzgxNDgyMy5wbmc=/original/59b2aV.png)

https://scorbutics.itch.io/point-of-attraction

ska Pong - basic Pong game as a beginner tutorial
https://github.com/Scorbutics/SkaPong

# Tutorials

https://github.com/Scorbutics/ska/wiki/Basic-game-example

License noonegivesafuck @2020

## Background jobs and chunk streaming

Header only, standard C++ (the plain C++ of a game and the modules of its web workers use them without linking the engine).

- `ska::jobs::Worker<Job, Result>` (`Core/Jobs/Worker.h`) : a serial worker. Natively a thread running `Work::run` ; on the
  web a web worker (`Work::web` : its script, its function, the job and its replies as bytes, an optional first message).
  `Run::OnPost` and `Run::OnStep` do the jobs in the game itself (the fixed step : the same work at the same steps). `post`,
  `urgent`, `replace` (the jobs waiting), `poll`, `wait`, `finish`.
- Lockstep (`SKA_JOBS=lockstep`, or `ska::jobs::setLockstep` : the tests only) : what is posted to a worker in the background
  is done when the post returns, natively (a web worker cannot be waited for) ; logged. `ska::jobs::pending()` : the jobs of
  all the workers not done yet.
- `ska::jobs::FileBundle` (`Core/Jobs/FileBundle.h`) : files as one block of bytes, a message of a web worker.
- `ska::streaming::Grid` (`World/Streaming/ChunkGrid.h`) : a world cut into chunks `<prefix>_<x>_<y>`.
- `ska::streaming::ChunkGeneration` : the chunks of a world written as the player comes near them (the game gives the writer).
- `ska::streaming::ChunkStreamer<Data>` : which chunks are loaded around the player, prepared away from the game, staged a part
  a step, unloaded far away. The game is its `ChunkHost` : it reads, stages and unloads a chunk.

## Native functions of the scripts

`Scripting/Values.h` : `Bind(builder, "name", lambda)` binds a function of a script template to a lambda with typed
parameters (int, bool, double, `const std::string&`, `const NodeValue&` as it comes) ; `Value`, `List`, `ToInt`, `ToString`
convert the values. `ScriptVM::callOr` calls a script and gives a value of its own when it cannot.

## Screens drawn by hand, PNG

`ska::ui` (ska_draw `Graphic/Ui`) : screens that draw themselves each frame with a theme of colours and panels by name
(`Canvas`, `Layer`, `ChoiceList`, `theme`, `Palette` ; `setSources` : the palette file and the images of the theme ;
`setTextSize` : texts bigger on a small screen), and `ScreenModel`, a screen described as data (what a script lays out ;
standard C++). `Core/Utils/Png.h` (`ska::png`) : PNG read and written, BMP written, zlib, header only.

## Files read : `ska::Assets`

Every file the engine and a game read (their data, the scripts, the saves, the worlds) goes through `ska::Assets` (skabase
`Base/IO/Assets.h` : `read` a whole file, `exists`, `list` a folder sorted, `stream` in place of a `std::ifstream`), never
a `std::ifstream` ; what is written stays `std::ofstream` / `std::filesystem`. By default a folder (the paths as given) ;
`Assets::use` puts another reader : `Core/SDLAssets.h` reads through SDL (`SDL_LoadFile`, `SDL_GetPathInfo`,
`SDL_EnumerateDirectory` : on Android a relative path is found in the storage of the app, else in its package), chosen by
`UseSDLAssets()` at the start of a game on Android, or with `SKA_ASSETS=sdl` to try it on a desktop. The images, sounds and
fonts are opened by SDL from their paths (`SDL_IOFromFile` : the package too), as `Assets::resolve` gives them. Packs : folders laid
over the files (`Assets::layer`, the last on top) : a relative path is read from the top one that has it, else as given (an absolute path in the folder of the game when the layers were laid too : the scripts imported "wd:" ; one out of it is the file itself) ; a folder
lists what they all hold ; the paths of `Assets::merge` are their versions joined (a file) or gathered (a folder), the base first,
and a layer that replaces (`Layer::replaces`) cuts those below it for the ones it has ; a layer with `Layer::only` (folders or files) answers for those only, the rest of it not there ; `readAll` each version. Frames : each one a whole number of refreshes of
the display (`FrameClock::refreshesPerFrame`), its values drawn between their last two logic steps (`Interpolated`).
