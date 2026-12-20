# VibeGram Workspace Agent Rules

This file is for every AI agent working anywhere under D:\VibeGram. Read it
before editing or building anything. It overrides generic habits; follow it
together with the operator's current request. The operator speaks Russian, so
keep chat updates and reports in Russian unless asked otherwise.

## 1. Workspace layout

- Workspace root: D:\VibeGram
- Desktop upstream source: D:\VibeGram\desktop\tdesktop (git branch mod,
  based on upstream tag v7.5.3, commits on top of 2ace1e8945).
- Desktop build tree: D:\VibeGram\desktop\out (CMake binary directory,
  outside the source repo).
- Desktop scripts: D:\VibeGram\desktop\scripts
- Desktop artifacts: D:\VibeGram\artifacts\desktop; unpacked portable copy:
  D:\VibeGram\desktop\portable\Telegram
- Android upstream source: D:\VibeGram\android\Telegram-Android-13.4.6
  (currently stock master at 4a0740dc2, 13.4.6/7421).
- Android script: D:\VibeGram\android\scripts\build_android.cmd; artifacts:
  D:\VibeGram\artifacts\android
- Custom desktop code: D:\VibeGram\desktop\tdesktop\mod (modules accounts,
  vibegram; tests in mod/tests; module docs in mod/README.md).
- Documentation: D:\VibeGram\AGENTS.md and desktop repo docs under
  D:\VibeGram\desktop\tdesktop\mod\: README.md, ORIGINAL_CHANGES.md,
  DEV_WORKFLOW.md, BUILD_STATUS.md, PLAN.md, research\.
- Clean single-folder deps directory for fresh builds:
  D:\VibeGram\desktop\deps (Libraries, ThirdParty, out, logs, mod-test-out)
  sits beside the source repo D:\VibeGram\desktop\tdesktop. Script
  scripts\first_build.cmd creates hidden junctions desktop\Libraries ->
  deps\Libraries and desktop\ThirdParty -> deps\ThirdParty for upstream
  CMake/prepare compatibility; path overrides via BUILD_ROOT/SOURCE_ROOT.
  The current working build remains in the legacy layout at
  D:\VibeGram\desktop.
- Upstream repos have their own AGENTS.md files (for example
  tdesktop\AGENTS.md and tdesktop\Telegram\SourceFiles\AGENTS.md). Never
  edit or delete them. Respect upstream conventions when reading their code;
  this workspace file controls where our code lives and how we build/test.

## 2. Upstream source policy (hard rule)

1. Do not modify official Telegram sources unless it is truly unavoidable.
   Treat tdesktop and Telegram-Android-13.4.6 as upstream code.
2. When an official file must be touched, make the smallest possible hook:
   an include and a call, condition, or accessor that delegates to mod/.
   Do not refactor, reformat, rename, or move upstream code. Prefer public
   upstream APIs/builders so the hook stays tiny.
3. Record every official-file change immediately in the change log at the
   root of the selected build folder:
   - desktop: D:\VibeGram\desktop\tdesktop\mod\ORIGINAL_CHANGES.md
   - android: D:\VibeGram\android\ORIGINAL_CHANGES.md
   Record: date/commit, exact official file path, what changed (the hook), why
   it could not live in mod/, and how to verify it. If a hook is removed,
   update the log too. Keep the logs accurate - they are the audit trail.
4. Never put our logic, tests, scratch files, or new resources directly into
   official source directories. Everything of ours belongs in a dedicated
   mod/ directory (see section 3).

## 3. Module code layout

- Put all custom functions/classes/assets in a separate mod/ folder:
  - Desktop: D:\VibeGram\desktop\tdesktop\mod
  - Android: use a mod/ directory inside the Android source tree once Android
    changes are needed.
- Existing desktop modules:
  - mod/accounts/ - account-limit removal logic (pure C++);
  - mod/vibegram/ - VibeGram Settings page, SVG logo and .qrc;
  - mod/tests/ - standalone tests for pure logic;
  - mod/CMakeLists.txt - builds modules/tests and registers module sources
    with the Telegram target;
  - mod/README.md - module architecture, hooks, test instructions.
- The only build-system hook for desktop is the single add_subdirectory(mod)
  line in the upstream root CMakeLists.txt; all custom sources are listed in
  mod/CMakeLists.txt, not in upstream files.
- Keep modules small and split logic from Qt/UI where practical so pure logic
  can be tested without launching the client.

## 4. Tests, scripts and temporary files hygiene

- Do not scatter test code, debug helpers, mock data, or generated logs across
  the source tree.
- Put project scripts in one place per platform:
  - desktop: D:\VibeGram\desktop\scripts
  - android: D:\VibeGram\android\scripts
- Put test sources in tdesktop\mod\tests; put test build output in one
  external folder, D:\VibeGram\desktop\mod-test-out (never inside tdesktop
  or out).
- Logs belong in D:\VibeGram\desktop\logs (or Android equivalent).
  Smoke-test profiles use an isolated -workdir named
  D:\VibeGram\desktop\smoke-profile-<name> and must be deleted after the
  test.
- Use %LOCALAPPDATA%\Temp\opencode for scratch files and clean them up.
  Never leave tdata copies, secrets, or temporary accounts in the repo or
  artifacts.
- Remove temporary preview/debug/test-only hooks and features when testing is
  finished (for example, the account-list preview mode was removed after the
  operator checked it). Do not ship test scaffolding in the client.

## 5. Build workflow: DEV ONLY by default

While developing/testing, never run a release build, never repack the portable
archive, and never update release hashes/artifacts unless the operator
explicitly says that a release is actually needed. Iterate with the dev client
only.

### 5.1 Desktop dev mode (fast loop, optimized Release objects)

Scripts live in D:\VibeGram\desktop\scripts:

- dev_build.cmd - incremental build of out\Release\TelegramDev.exe.
- dev_run.cmd - build and restart TelegramDev.exe on the existing profile.
- dev_link_profile.ps1 - switches generated out\Telegram\Telegram.vcxproj to
  the dev link profile.

How it works:

- Dev builds reuse the already compiled, optimized Release objects in
  out\Telegram\*.dir\Release (normal /O2 Release flags; this is NOT a slow
  Debug build).
- dev_link_profile.ps1 patches only the generated out\Telegram\Telegram.vcxproj
  (Release/x64 link settings): target name TelegramDev, /DEBUG:FASTLINK,
  /INCREMENTAL, separate out\Release\TelegramDev.pdb and TelegramDev.ilk,
  and turns off /OPT:REF so incremental linking works. Telegram.exe is not
  touched.
- If D:\VibeGram\desktop\out\Release\TelegramDev.exe is running and locks
  the build output (LNK1168), the assistant may close that dev client so
  dev_build.cmd can finish the build. Never rename or move build outputs
  (no .old-* files) to work around a locked file; do not close unrelated
  processes. After every build the fresh dev client must be at exactly
  D:\VibeGram\desktop\out\Release\TelegramDev.exe (the operator has a
  shortcut to this path).
- dev_run.cmd stops only D:\VibeGram\desktop\out\Release\TelegramDev.exe,
  runs dev_build.cmd, then starts
  out\Release\TelegramDev.exe -workdir D:\VibeGram\desktop\out\Release.
  That -workdir points at the existing logged-in out\Release\tdata; close the
  normal Telegram.exe before using dev (shared tdata / single instance). Do not
  kill unrelated processes such as D:\Telegram\Telegram.exe.
- Measured timings in this workspace: incremental link without changes ~11 s;
  edit one mod/vibegram/mod_vibegram.cpp + compile + link ~15 s; switching from
  a normal Release link profile back to dev ~21 s. The one-time first dev link
  took ~90 s and created TelegramDev.pdb (~5.8 GB) and TelegramDev.ilk (~4 GB).
  Keep those files for fast iterations; deleting them makes the next dev link
  a full link again.
- build_debug.cmd / Debug configuration is currently not used: the initial
  Debug build failed with "C1090: PDB API call failed" on a >2.5 GB compiler
  PDB. Do not waste time on Debug unless the operator explicitly asks to fix or
  use it.

#### First-time initialization (clean workspace)

1. Prerequisites are already installed in this workspace: Visual Studio 2022
   (C++ x64 toolset v143), Qt 6.12.1/static libs under
   D:\VibeGram\desktop\Libraries, NuGet packages, 7-Zip. Do not move them to
   paths with spaces.
2. Configure CMake once:
   cmd.exe /d /c D:\VibeGram\desktop\scripts\configure.cmd
   It loads vcvars64, generates out/ for Visual Studio 17 2022 x64 with the
   official Telegram Desktop API credentials (TDESKTOP_API_ID=2040,
   TDESKTOP_API_HASH=b18441a1ff607e10a989891a5462e627), Release linker
   /INCREMENTAL:NO and CMAKE_SUPPRESS_REGENERATION=ON. Run it only on a clean
   checkout or after changing CMakeLists.txt/.qrc/file lists.
3. Populate Release objects once. Dev linking needs compiled Release objects
   in out/. On a truly clean tree, run
   cmd.exe /d /c D:\VibeGram\desktop\scripts\build_release.cmd once (or
   cmake --build out --config Release --target Telegram) to compile all
   upstream libraries/objects and create the first out\Release\Telegram.exe.
   This is one-time environment setup, not a product release; in the current
   workspace out/ is already populated - do not repeat it during normal work.
4. Run cmd.exe /d /c D:\VibeGram\desktop\scripts\dev_build.cmd once. The
   first dev link (creating TelegramDev.exe/.pdb/.ilk) takes ~90 s; afterwards
   use dev_run.cmd for iterations.
5. If new files/resources are added or removed in mod/, update
   mod/CMakeLists.txt, run configure.cmd once (this resets generated
   Telegram.vcxproj to the normal Release profile), then run dev_build.cmd or
   dev_run.cmd again - they reapply the dev link profile automatically.

#### Running pure-logic tests

From D:\VibeGram\desktop\tdesktop (keep test build output outside source):

    cmake -S mod -B D:\VibeGram\desktop\mod-test-out -G "Visual Studio 17 2022" -A x64
    cmake --build D:\VibeGram\desktop\mod-test-out --config Debug
    ctest --test-dir D:\VibeGram\desktop\mod-test-out -C Debug --output-on-failure

Test binary: D:\VibeGram\desktop\mod-test-out\mod\Debug\test_mod_accounts.exe.
Add new standalone tests under mod/tests/ and register them in mod/CMakeLists.txt.

### 5.2 Release build - ONLY on explicit operator request

Do this only when the operator clearly says a release build / release client
is needed now. Never run it automatically after edits.

1. Close any running D:\VibeGram\desktop\out\Release\Telegram.exe (and
   TelegramDev.exe if it locks files). Do not kill unrelated processes.
2. Run:
   cmd.exe /d /c D:\VibeGram\desktop\scripts\build_release.cmd
   This first runs disable_release_pdb.ps1, which switches generated
   Telegram.vcxproj back from dev profile to normal Release profile:
   TargetName=Telegram, incremental off, no debug info/PDB
   (GenerateDebugInformation=false), OptimizeReferences=true. Then it builds
   out\Release\Telegram.exe (~1-2 min link). Do not edit generated vcxproj by
   hand.
3. Verify the release binary: size/time/SHA-256, smoke-launch it in an isolated
   -workdir D:\VibeGram\desktop\smoke-profile-<name> (kill only the PID you
   started), then delete the smoke profile.
4. If the operator wants the portable release updated, copy into a fresh
   D:\VibeGram\desktop\portable\Telegram:
   Telegram.exe, modules\x64\TelegramWidgetHelper.exe,
   modules\x64\d3d\d3dcompiler_47.dll; pack with
   "C:\Program Files\7-Zip\7z.exe" a -tzip -mx=9 <zip> Telegram into
   D:\VibeGram\artifacts\desktop\td-portable-win-x64-7.5.3-mod.zip, check
   with 7z t, record bytes and SHA-256.
5. Update D:\VibeGram\desktop\tdesktop\mod\BUILD_STATUS.md with the release
   facts. Do not update portable/artifacts or release hashes during ordinary
   dev iterations.
6. The next dev_run.cmd / dev_build.cmd automatically switches back to the dev
   profile; no manual cleanup of TelegramDev.* is needed.

### 5.3 Android

- Android source is currently stock (master at 4a0740dc2, no mod/ yet;
  D:\VibeGram\android\ORIGINAL_CHANGES.md records this).
- Build script: D:\VibeGram\android\scripts\build_android.cmd runs Gradle
  :TMessagesProj_App:assembleAfatDebug; APK goes to
  D:\VibeGram\android\Telegram-Android-13.4.6\TMessagesProj_App\build\outputs\apk\afat\debug\app.apk
  and is copied to D:\VibeGram\artifacts\android\Telegram-Android-13.4.6-afatDebug.apk.
- Apply the same rules for Android changes: custom code in mod/, minimal
  official hooks logged in android\ORIGINAL_CHANGES.md, no test litter, no
  release builds unless explicitly requested.

## 6. Documentation and git state

- D:\VibeGram\desktop\tdesktop\mod\README.md - module layout, hooks, tests.
  Update docs when behavior, files, or commands change.
- D:\VibeGram\desktop\tdesktop\mod\ORIGINAL_CHANGES.md and
  D:\VibeGram\android\ORIGINAL_CHANGES.md - audit logs of official-file
  changes.
- D:\VibeGram\desktop\tdesktop\mod\DEV_WORKFLOW.md - quick command reference
  for dev/release.
- D:\VibeGram\desktop\tdesktop\mod\BUILD_STATUS.md - current known-good
  build/artifact state and verification notes.
- D:\VibeGram\desktop\tdesktop\mod\PLAN.md and mod\research\ - roadmap and
  research notes.
- D:\VibeGram\desktop\tdesktop is the git repo for desktop work (branch mod).
  Make focused commits with clear messages; never rewrite upstream history;
  never commit out/, tdata, logs, binaries, or secrets. Leave git status clean
  after completing a task (scripts outside the repo are tracked by the
  workspace docs instead).

## 7. Working style with the operator

- Keep the operator in the loop in Russian: one or two sentences before a
  significant step (what and why), short factual updates after it, and a clear
  explanation when something fails (what failed, likely cause, next attempt).
  Do not blindly fire off long chains of commands.
- Prefer the dev loop above; make a release build only on explicit request.
- Ask before destructive or disruptive actions (killing the operator's running
  Release client, overwriting profiles, deleting user data, etc.), except that
  the running dev client TelegramDev.exe may be closed to finish a dev build
  as described in section 5.1. Never rename build outputs.
