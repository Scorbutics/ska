# ska engine

How to reach the running game (launch, remote eval in skalang, screenshots, replays): @AGENTS.md

2D game engine (SDL3, Chipmunk2D), ECS based, scripted with skalang (`external/skalang`; skalang, skabase and skalog are folders of this repository, not submodules: one commit changes them with the engine). Games (ex: Smash & Dash) embed it as a submodule and are libraries loaded by the `ska_main` launcher.

## Build and tests

```sh
cmake -S . -B build && cmake --build build -j8
build/bin/ska_core_test && build/bin/ska_scripting_test   # also ska_ai_test, ska_gui_test, ska_particle_test, ska_world_test
```

Options: `SKA_BUILD_DEMOS` (the physics demos; on when the engine is built alone, off in a game), `SKA_PHYSIC_HOMEMADE` (the homemade physics, deprecated, off: `ska_physic_chipmunk` replaces it), `SKA_PRECOMPILED_HEADERS` (the C++ standard headers precompiled for every C++ target, `cmake/SkaPrecompiledHeaders.cmake`; off on the web). ccache is used when it is installed (`cmake/SkaCompilerCache.cmake`, also included by the games).

Run the tests from the repository root: `ska_gui_test` loads `resources/Fonts` relative to the working directory (it needs a display: `xvfb-run` without one).

Web (Emscripten): `cmake/SkaWeb.cmake` (`ska_web_executable`: the game, the engine and SDL linked in one page; the functions loaded by name are found in a generated table, `DynamicLibraryStatic` in skabase), `tools/web/build_deps.sh <prefix>` builds the SDL3 libraries for it. SDL's `checkFramebufferStatus` at each change of render target costs much of a frame, but it is what keeps the page from queuing GPU work without end (answered from a cache: 20 s of work behind): leave it. The logic catches up 6 steps at most after a long frame. On the web `SKA_PLATFORM_WEB` is defined (with `SKA_PLATFORM_LINUX`), there is no thread (the logger runs its commands at once) and the browser calls each frame (`GameCore::run`, `frame`).

Linux CI: `.github/workflows/linux.yml` (an Ubuntu 26.04 container: its SDL3 packages, lavapipe for the `gpu` renderer, xvfb).

Rerun `cmake -S . -B build` after adding a source file (the sources are globbed). The build also checks the module boundaries and the scripting test scripts.

## Modules

- `ska_core`: ECS (entities, components, systems; `EntityManager::hold`/`release`: a component taken away a while, kept aside and put back as it was, counted for several owners: a menu, a dialog, a battle, `Engine.disableComponent`), events, the `ScriptRunner` interface (`Core/ECS/Basics/Script`), the SDL3 calls (`SDLLibrary`, loaded at run time).
- Drawing: `ska_draw` (`SDLRenderer` on the SDL3 `gpu` driver when possible). Shaders: `Graphic/Shader.h`, GLSL compiled by `ska_compile_shaders` (`cmake/SkaShaders.cmake`), used by `RenderEffect::shader` and `Renderer::setScreenShader` (README "Shaders"). Zoom: `CameraSystem::zoomTo`/`setZoom`; the game calls `DrawableContainer::setWorldZoom(zoom, interfacePriority)`: the drawings below that priority are drawn in a texture stretched to the screen (`Renderer::beginWorld`/`endWorld`), the interface is not zoomed. The drawings sorted by depth (the sprites of `GraphicSystem`, the standing tiles of `LayerDepthRenderable`) take priorities from the top of the camera (`DepthPriority`, `Core/Priorized.h`): a world of any size, the same priorities.
- `ska_draw`, `ska_gui`, `ska_audio`, `ska_particle`, `ska_ai`, `ska_physic_chipmunk`, `ska_world` (tile maps, chipsets): engine features.
- `ska_script`: `ScriptRefreshSystem`, the script triggers (map events, tiles) giving the scripts to the runner of their file extension.
- `ska_scripting`: the skalang runner (`ScriptVM`) and the engine functions given to the scripts (`EngineModule`, template `src/scripts/ska.engine.miniska`).

## Boundaries (checked at each build, `cmake/CheckBoundaries.cmake`)

- The engine modules know nothing about the scripting: they do not include skalang or `ska_scripting` headers. They start scripts through `ScriptRunner`.
- `ska_scripting` only depends on `ska_core` among the engine modules.
- C++ (ECS systems) owns the per frame work. Scripts own the content and the sequencing: they call verbs (move, wait, message...) and wait for their completion (a native function suspends the script, a completion event resumes it). Do not make scripts poll every frame.

## Scripting

- Scripts are skalang scripts: read `external/skalang/doc/LANGUAGE.md` before writing one. Keep skalang's rules: strong static typing, no implicit conversion, no null value.
- A native module is a `lang::Module` with a template script declaring its functions (`bind:<name>` → `<name>.miniska`). Update the template with the C++ binding: the static check (`skalang_check_scripts`, using `SKA_SCRIPT_TEMPLATES_DIR`) compiles the game scripts against the templates.
- A function that waits (ex: `Engine.wait`) suspends the script (`interpreter.suspend()`), and the VM resumes it when the action is over.
- Entities cross the boundary as handles (`EntityHandles`): never give a raw `EntityId` to a script, never use an `int` from a script as an `EntityId` without `handles.entity(...)`.
- Engine → scripts: `ScriptVM::call<T>` for a value needed right away (no wait allowed), hooks (`declareEvent`, `EngineModule::emit`) for events. Neither can run while a script step runs: calls throw, emits are deferred.
