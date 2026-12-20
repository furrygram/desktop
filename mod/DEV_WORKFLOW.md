# Dev-режим VibeGram Desktop

Быстрый цикл правок без финальной Release-сборки и упаковки.

## Команды

- `D:\VibeGram\desktop\scripts\dev_run.cmd` — пересобрать изменённое и запустить
  `D:\VibeGram\desktop\out\Release\TelegramDev.exe` на существующем профиле
  `out\Release\tdata`. Обычный `Telegram.exe` перед этим должен быть закрыт
  (общий `tdata` / single instance).
- `D:\VibeGram\desktop\scripts\dev_build.cmd` — только собрать
  `TelegramDev.exe`, без запуска.
- `D:\VibeGram\desktop\scripts\build_release.cmd` — обычная финальная сборка
  `out\Release\Telegram.exe` (запускать, когда нужен релизный клиент).

## Как это работает

- Dev-сборка использует те же оптимизированные объекты `Release` (`/O2`), что и
  релиз, — никакой медленной Debug-конфигурации.
- `dev_link_profile.ps1` переключает сгенерированный
  `out\Telegram\Telegram.vcxproj` в dev-профиль линковки:
  `/DEBUG:FASTLINK` + `/INCREMENTAL`, выход `out\Release\TelegramDev.exe`,
  отдельные `TelegramDev.pdb` / `TelegramDev.ilk`; `Telegram.exe` не трогается.
- `build_release.cmd` через обновлённый `disable_release_pdb.ps1` возвращает
  обычный Release-профиль и собирает `Telegram.exe` без PDB/debug info.
- Замеры на этом проекте: первичная dev-линковка ~90 сек (разово создаёт PDB/ILK),
  повторная линковка без изменений ~11 сек, правка `mod_vibegram.cpp` + линковка
  ~15 сек, переключение Release → dev ~21 сек.
- Если менялись `CMakeLists.txt` / qrc / список файлов — один раз запустить
  `scripts\configure.cmd`, затем `dev_build.cmd` / `dev_run.cmd` снова включают
  dev-профиль.

## Ограничения

- Горячей замены кода в запущенном C++/Qt-клиенте нет: после правки
  `dev_run.cmd` перезапускает `TelegramDev.exe` (это ~11–15 сек).
- Debug-конфигурация не используется: первая сборка Debug упала с `C1090: PDB
  API call failed` на compiler PDB > 2.5 ГБ; dev-профиль поверх Release-объектов
  быстрее и стабильнее.
- `TelegramDev.pdb` (~5.8 ГБ) и `TelegramDev.ilk` (~3-4 ГБ) занимают место в
  `out\Release` и `out\Telegram\Telegram.dir\Release`. Если их удалить,
  следующий dev-линк снова будет полным (~90 сек).

## Чистая сборка с нуля в одном каталоге (`deps`)

Для новой машины или чистого клона все зависимости, кэши и результаты сборки
складываются в один каталог `D:\VibeGram\desktop\deps`:

- `deps\tdesktop` — исходники (клон репозитория, ветка `mod`);
- `deps\Libraries` и `deps\ThirdParty` — зависимости и инструменты
  (`Telegram\build\prepare\win.bat` кладёт их рядом с исходником, поэтому
  исходник живёт внутри `deps`);
- `deps\out` — CMake-дерево сборки;
- `deps\logs` — логи сборок;
- `deps\mod-test-out` — сборочный каталог тестов;
- `deps\portable` — при необходимости распакованная portable-копия.

Первый билд:

```powershell
D:\VibeGram\desktop\scripts\first_build.cmd <git-url>
```

Если `deps\tdesktop` уже существует, URL можно не указывать. Скрипт при
необходимости клонирует репозиторий с сабмодулями, вызывает upstream prepare,
конфигурирует CMake и собирает Release `Telegram.exe`.

Все скрипты (`configure.cmd`, `dev_build.cmd`, `dev_run.cmd`,
`build_release.cmd`, `test_mod.cmd`) понимают переменную `BUILD_ROOT`:

```powershell
$env:BUILD_ROOT = 'D:\VibeGram\desktop\deps'
D:\VibeGram\desktop\scripts\test_mod.cmd
```

Без `BUILD_ROOT` скрипты работают со старой раскладкой в
`D:\VibeGram\desktop` (текущая рабочая сборка). Перенести уже собранное
дерево `out` в `deps` без полной пересборки нельзя: старые абсолютные пути
зашиты в CMake-кэш и объектные файлы.
