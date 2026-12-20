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
- `TelegramDev.pdb` (~5.8 ГБ) и `TelegramDev.ilk` (~4 ГБ) занимают место в
  `out\Release` и `out\Telegram\Telegram.dir\Release`. Если их удалить,
  следующий dev-линк снова будет полным (~90 сек).
