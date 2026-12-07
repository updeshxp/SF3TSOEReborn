# AGENTS.md — SF3TSOEReborn Project Guide

Guidance for agents (and maintainers) working on this repository. Captures the
project architecture, the extension points, and the address-identification
methodology needed to enhance and maintain this ReXGlue static recompilation of
**Street Fighter III: 3rd Strike Online Edition** (XBLA, Xbox 360 PowerPC).

---

## 1. What this project is

Static recompilation of the Xbox 360 `default.xex` into native x86_64/ARM64 code,
built on the [ReXGlue SDK](https://github.com/rexglue/rexglue-sdk). The XEX is
converted to C++ at build time by `rexglue codegen`, then wrapped in a small host
runtime (logging, overlays, hooks) so the game runs natively and is moddable like
a PC port.

**Key fact:** the recompiled game code is **NOT in the repo**. The `generated/`
directory is gitignored and regenerated from `assets/default.xex` on every build.
What *is* checked in:

- Codegen config (`sf3tsoereborn_config.toml`, `sf3tsoereborn_tu_config.toml`)
- Host runtime source (`src/`)
- Build/scaffolding scripts (`scripts/`)
- The SDK itself lives in `sdk/` (downloaded, not committed as source)

This means "menu/settings" split into two independent layers:

1. **Host-side runtime settings** (ReXGlue CVars) — emulator wrapper options.
2. **The game's own menus/settings** — PowerPC code inside the XEX, recompiled
   to `sub_XXXXXXXX` functions.

They are extended through entirely different mechanisms (Sections 4 and 5).

---

## 2. Repository layout

```
.
├── CMakeLists.txt              # build orchestration + icon/version generation
├── CMakePresets.json           # win/linux x amd64/arm64 x debug/release/relwithdebinfo
├── sf3tsoereborn.toml          # persisted host cvars (keybinds, GPU, dumps, ...)
├── sf3tsoereborn_manifest.toml # codegen manifest (entrypoint, includes)
├── sf3tsoereborn_config.toml   # VANILLA codegen config: functions/switch_tables/hooks
├── sf3tsoereborn_tu_config.toml# TITLE-UPDATE codegen config (relocated addresses)
├── .sdk-version                # pinned SDK repo + tag (birabittoh/rexglue-sdk)
├── scripts/
│   ├── build.py                # downloads/pins SDK, staggers codegen + cmake build
│   ├── run.py                  # launches exe with correct CLI args
│   ├── download-sdk.py         # fetches pinned SDK release
│   ├── extract_game.py         # XDVDFS ISO -> assets/ (default.xex)
│   ├── extract_game_xbla.py    # XBLA LIVE/STFS package -> assets/
│   ├── extract_tu.py           # STFS TU package -> .xexp delta patch + .str tables
│   ├── extract_dlc.py          # DLC STFS packages -> per-package dirs + .header files
│   └── gen-icon.py             # decrypts XEX resources -> window/exe icon
├── src/
│   ├── main.cpp                # REX_DEFINE_APP entrypoint
│   ├── sf3tsoereborn_app.h     # Sf3tsoerebornApp : rex::ReXApp (the main hook surface)
│   └── xbox_live.cpp           # XAM import hooks (sign-in, privileges, voice)
└── sdk/                        # ReXGlue SDK (headers + prebuilt libs + share/ source)
    ├── include/rex/...         # public API (hooks, cvars, codegen, memory, ui, ...)
    └── share/rexglue/rex_app.cpp # ReXApp implementation (overlay stack setup)
```

`.gitignore` also ignores `assets/`, `generated/`, `out/`, `mods/`, `dumps/`,
`/sdk/`, the built exe/dll/so, and `/src/*.generated.*`.

---

## 3. Build pipeline (how codegen maps game code → addresses)

`scripts/build.py` orchestrates:

1. **Codegen** — runs `rexglue codegen <manifest>` against `assets/default.xex`.
   The analyzer (`sdk/include/rex/codegen/analyze.h`) registers imports, scans
   code regions, discovers function blocks via `bl` xrefs / vtables / `.pdata`,
   fills gaps, resolves jumps, and seals functions. Output goes to `generated/`.
2. **CMake** — configures with the chosen preset and builds the exe, compiling
   the generated sources plus `src/*.cpp`.
3. **Packaging** — copies the exe + runtime libs, writes a default config.

Codegen is incremental: `build.py` hashes the XEX + config + manifest + SDK
version into `out/codegen.stamp` and skips codegen when unchanged
(`--force-codegen` overrides).
Local TU Build Command: `python scripts\build.py --sdk-dir sdk --tu tu00000003_00000000`

**Guest-address → host-symbol mapping** is produced in the generated
`PPCFuncMappings[]` array and generated `sub_XXXXXXXX` symbols. All guest VAs in
the configs are **XEX guest virtual addresses** (0x82xxxxxx range).

### Title updates (TU)
`build.py --tu` stages the matching `.xexp` delta patch as `assets/default.xexp`
and points codegen at `sf3tsoereborn_tu_config.toml` (via a throwaway
`.tu_build.toml`). The TU relocates the whole image, so *every* address in the TU
config differs from vanilla by a documented shift (see the `# shifted by ...`
comments in the TU config). `scripts/find_reloc.py` (referenced by the TU config,
implement locally if needed) maps vanilla VA → patched VA.

`CMakeLists.txt` compiles `SF3TSOEREBORN_TU=1` for TU builds, which disables the
vanilla-address hooks (achievements bridge) since those symbols don't exist in the
patched image.

---

## 4. Host-side settings (CVars) — how to add/extend

The ReXGlue runtime exposes settings as **CVars**, surfaced in the **F4 settings
overlay** and persisted to `sf3tsoereborn.toml`.

**Where they are defined:**
- `src/sf3tsoereborn_app.h`: `REXCVAR_DEFINE_BOOL(vsync, ...)`
- `src/xbox_live.cpp`: `REXCVAR_DEFINE_STRING(user_name, ...)`
- SDK-wide cvars: `sdk/include/rex/*/flags.h` (e.g. `fullscreen`, `resolution`,
  `vulkan_device`, `audio_volume`, `resolution_scale`, `present_*`, `d3d12_*`).

**Cardinal CVar API** (`sdk/include/rex/cvar.h`):
```cpp
REXCVAR_DEFINE_BOOL/INT32/INT64/UINT32/UINT64/DOUBLE/STRING/COMMAND(_ARGS)(
    name, default, "Category", "Description")
    .range(min,max) / .allowed({...}) / .lifecycle(rex::cvar::Lifecycle::k...) /
    .debug_only() / .validator(fn);

REXCVAR_GET(name);                 // read
REXCVAR_SET(name, value);          // write
REXCVAR_DECLARE(type, name);       // cross-file access
REXCVAR_QUERY(type, name);         // by-name registry lookup (slower)
rex::cvar::SetFlagByName(name, val, /*persist=*/true);
rex::cvar::RegisterChangeCallback(name, cb);  // bridge host UI <-> guest memory
```
Lifecycles: `kInitOnly`, `kHotReload` (default), `kRequiresRestart`.

**Adding a new host setting** is trivial and needs no game reverse-engineering —
define the cvar, it appears in F4 automatically.

**Custom settings UI:** override `ReXApp::OnCreateUserSettingsOverlay()` in
`Sf3tsoerebornApp` to return your own `ImGuiDialog` (gated by
`settings_manager_enabled`; see `sdk/include/rex/rex_app.h`).

---

### Codegen config schema (`sdk/include/rex/codegen/config.h`)
```toml
[functions]                 # unordered_map<uint32_t, FunctionConfig>
0x8XXXXXXX = { name = "...", size = N, end = N, parent = 0xYYYYYYYY }

[[switch_tables]]           # JumpTable: bctr address + index register + labels
address = 0x8XXXXXXX
register = 9
labels = [ ... ]

[[midasm_hook]]             # MidAsmHook: inline patch at an address
address = 0x8XXXXXXX
name = "MyHook"
registers = ["r3"]          # registers passed to the hook
return = true               # returnOnTrue / returnOnFalse / jumpAddress / afterInstruction

[rexcrt]                    # CRT function address overrides (name -> guest addr)
memcpy  = 0x8XXXXXXX
memset  = 0x8XXXXXXX
```
`FunctionConfig` fields: `size`, `end` (exclusive), `name` (else `sub_XXXXXXXX`),
`parent` (non-zero = discontinuous chunk of the parent function).

### Hook macros (`sdk/include/rex/hook.h`)
```cpp
REX_HOOK(subroutine, function);       // auto-marshaled native hook
REX_HOOK_RAW(name);                   // direct (PPCContext&, uint8_t* base)
REX_STUB(subroutine);                 // warn-and-return stub
REX_EXPORT(name, function);           // hook + registry export
REX_IMPORT(symbol, callable, sig);    // typed callable of a recompiled function
```
Signatures use `u32`, `mapped_u32`, `mapped_string`, `rex::be<>` etc. (`sdk/include/rex/types.h`).

### ReXApp lifecycle hooks (override in `Sf3tsoerebornApp`)
From `sdk/include/rex/rex_app.h`:
```
OnPreSetup          -> tweak RuntimeConfig backends
OnLoadXexImage      -> change XEX path
OnPostSetup         -> post-runtime-init (icon, FPS stats already wired here)
OnCreateDialogs     -> add custom dialogs / keybinds
OnConfigureFonts    -> add fonts
OnConfigureStyle    -> recolor overlay UI
OnFinalizePaths     -> async path resolution
OnPostInitLogging   -> add log sinks
OnPostLoadXexImage  -> DATA PATCHES (XEX mapped, module not launched)
OnPreLaunchModule   -> last chance to patch guest memory/code
OnPostLaunchModule  -> thread suspended, attach debuggers
OnGuestThreadExit   -> cleanup
OnCreateUserSettingsOverlay -> custom F4 settings UI (Section 4)
OnCreateImmediateDrawer     -> detached renderer mode
```

### Overlay keybinds (defaults, from `sdk/share/rexglue/rex_app.cpp`)
| Key | Bind name | Overlay |
|-----|-----------|---------|
| F1 | `bind_mod_manager` | Mod manager |
| F2 | `bind_shader_debugger` | Shader debugger |
| F3 | `bind_debug_overlay` | Debug overlay |
| F4 | `bind_settings` | Settings (cvar editor) |
| F7 | `bind_achievements` | Achievements |
| F10 | `bind_renderdoc_capture` | RenderDoc capture |
| Backtick | `bind_console` | Console |
| Y (pad) | — | Overlay menu |

All are rebindable via `rex::ui::RegisterBind()` / `SetBindKey()` (`sdk/include/rex/ui/keybinds.h`)
and the `bind_*` cvars persist to config.

---

## 5. Address identification for common settings (methodology)

1. **Read the codegen analyzer's own output (primary).** Build once, then inspect
   `generated/`: the `PPCFuncMappings[]` array and `sub_XXXXXXXX` symbols give the
   complete guest-address → host-symbol map. The analyzer auto-discovers functions
   via `bl` xrefs, vtables, `.pdata`, and gap-fill.

2. **Name functions in the config** to make them addressable:
   ```toml
   [functions]
   0x8XXXXXXX = { name = "OptionsMenuHandler" }
   ```
   Use `parent =` for discontinuous chunks (already used heavily).

3. **Inline-patch with midasm hooks** for small behavior changes without replacing
   a whole function (see Section 5 schema). Implement in `src/sf3tsoereborn_hooks.cpp`.

4. **Runtime memory search** for data/settings values (not code):
   `rex::memory::Memory::SearchAligned(start, end, values, count)` searches guest
   memory for a big-endian dword pattern (`sdk/include/rex/system/xmemory.h`).
   Read/write via `rex::memory::GuestPtr<T>(base, guest_addr)`. Run from a hook or
   a mod plugin, after the XEX is mapped.

5. **Hook the XAM/kernel imports** the game calls (pattern in `src/xbox_live.cpp`).
   Settings/saves likely go through XAM content APIs (`XamContent*`, `XamUser*`,
   `XamUserGetSignin*`, `XamContentCreate/Open`). Hook these to observe/override
   what the game persists or reads.
   - For in-game settings persistence, prefer import-level hooks as the first
     checkpoint because they are dispatched exactly like the already-working
     `user_name`/voice hooks. In the TU build, `SettingsWriteWrapper`
     (`0x82765678`) calls `__imp__XamUserWriteProfileSettings` after fetching the
     XUID; hook `__imp__XamUserWriteProfileSettings` to log/dump the actual save
     request even if a higher-level named function hook does not fire.
   - Naming guest functions in `sf3tsoereborn_tu_config.toml` is still useful for
     wrapper/menu probes, but do not treat lack of a wrapper log as proof that no
     save happened. Confirm at the import boundary first, then move outward to
     wrapper/caller hooks as needed.

6. **Guest memory model (for patches/hooks):**
   - `rex::memory::GuestPtr<T>(base, u32 guest_addr)` — cheap base-relative access.
   - `Memory::TranslateVirtual(guest_addr)` / `TranslatePhysical(guest_addr)` — host pointers.
   - `KernelState::memory()` / `REX_KERNEL_MEMORY()` — from within hook contexts.
   - Guest memory is **big-endian**: use `rex::be<T>`, `mapped_u32`, `mapped_string`, etc.
   - Guest argument convention: r3–r10 = args 0–7, stack at `r1 + 0x54 + (n-8)*8`;
     FPRs f1–f13 for floats. Handled automatically by `REX_HOOK`/`HostToGuestFunction`.

7. **TU address mapping:** when working with a title-update build, translate
   vanilla addresses to patched-image addresses (see the shift comments in
   `sf3tsoereborn_tu_config.toml` and `scripts/find_reloc.py`).

### Known addresses already in the configs
- Vanilla `[functions]` (gap-fill / indirect-call targets) and `switch_tables`:
  `0x826070F8`, `0x826E41A8`, `0x82328F28`, `0x82399940`, `0x82376628`,
  `0x823767C0`, plus the `sub_822F0E28` / `sub_82375D38` chunks.
- TU `[functions]`: `0x82BFF120`, `0x82C43920`, `0x82AC5130`, `0x826D0890`,
  `0x823C6348`, `0x827AEB70`, `0x82437470`, plus relocated switch tables.
- `src/xbox_live.cpp` hooks `__imp__XamUserGetSigninState`,
  `__imp__XamUserGetSigninInfo`, `__imp__XamUserCheckPrivilege`,
  `__imp__XamVoiceIsActiveProcess`, other present voice imports, and
  `__imp__XamUserWriteProfileSettings` for settings-save observation. This
  XEX/TU does **not** import `XamVoiceSetMicArrayIdleUsers`, so a hook for that
  symbol will not fire.

---

## 6. Modding (distributable extensions)

The SDK supports native code mods via `IModPlugin` (`sdk/include/rex/system/mod_plugin.h`):

- A mod folder contains `mod.toml` (+ optional `code/yourmod.dll`).
- The DLL exports `rex_mod_abi_version()` and `rex_mod_create(abi, ctx)`.
- `IModPlugin` lifecycle: `OnCreateDialogs`, `OnModuleLaunched`, `OnShutdown`.
- `ModHostContext` gives `Runtime*`, `WindowedAppContext*`, `Window*`,
  `InputSystem*`, plus `mod_root`/`mod_name`. Everything else (cvars, keybinds,
  kernel state, memory, ImGui) is reachable via public SDK API.
- `mod.toml` supports `requires`, `load_after`, `conflicts`, `game_version`,
  `platform`, `code`.

This is the recommended path for shipping menu/settings extensions without
forking the repo.

Asset replacement: texture/shader mod roots and a dump root are wired in
`LaunchModule` (textures/, shaders/, and `ModDumpRoot()`).

---

## 7. Common extension recipes (cheat sheet)

| Goal | Where / how |
|------|-------------|
| Add a host setting (F4 panel) | `REXCVAR_DEFINE_*` in a `.cpp` |
| Custom settings UI | override `OnCreateUserSettingsOverlay()` |
| Hook a game function | `REX_HOOK` + `[functions] name=` |
| Inline-patch game code | `[[midasm_hook]]` + hook impl |
| Change a game setting default | `SearchAligned` + patch in `OnPostLoadXexImage` |
| Expose a game setting in host UI | `RegisterChangeCallback` bridging cvar ↔ guest memory |
| Ship a distributable extension | mod folder + `IModPlugin` DLL |
| Add overlay/keybind | `rex::ui::RegisterBind()` in `OnCreateDialogs` |
| Support a new game revision (TU) | add relocated config + `find_reloc.py` mapping |

---

## 9. Build prerequisites & commands

- Dependencies: clang (clang++-20 on Linux), CMake ≥ 3.25, Ninja, Python ≥ 3.11,
  Vulkan headers. (Windows: `scoop install llvm cmake ninja`.)
- SDK: `python scripts/download-sdk.py --pinned` (reads `.sdk-version`).
- Game: place ISO / XBLA package, then `python scripts/extract_game.py` (ISO) or
  `python scripts/extract_game_xbla.py` (XBLA) → `assets/default.xex`.
- Build: `python scripts/build.py --release` (or `--tu <packages>` for a TU).
- Run: `python scripts/run.py` (adds `--game_data_root=assets --gpu_plugin=xenos
  --license_mask=1`; extra args forwarded, e.g. `--vulkan_device 1`).

---

## 10. Maintenance notes & gotchas

- **Never commit** `assets/`, `generated/`, `default.xex`, built binaries, or the
  TU `.xexp` — recompiled output is non-redistributable (see README/License).
- The recompiled guest code is **big-endian**; always use `rex::be<>` /
  `mapped_*` types for guest structs.
- `PPCContext` layout, arg marshaling, `REX_FUNC`/`REX_WEAK_FUNC` helpers are in
  `sdk/include/rex/ppc/context.h` and `sdk/include/rex/ppc/function.h`.
- The overlay stack and path/config init order are authoritative in
  `sdk/share/rexglue/rex_app.cpp` (`SetupOverlays`, `SetupEnvironment`,
  `ConstructRuntime`, `LaunchModule`).
- When modifying `ModInfo` / `ModHostContext`, only append fields (ABI stability);
  bump `kModPluginAbiVersion` for `ModHostContext`/`IModPlugin` changes.
- Incremental codegen is keyed on a hash in `out/codegen.stamp`; after changing
  the XEX or any codegen config, codegen reruns automatically.