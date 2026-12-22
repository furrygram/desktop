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

## Чистая сборка: исходники отдельно, все кэши в `deps`

Для новой машины или чистого клона исходники и всё сгенерированное лежат
рядом, но раздельно:

```text
D:\VibeGram\desktop\
  tdesktop\      исходники (git-репозиторий, ветка mod, модули в mod\)
  deps\          все зависимости, кэши и сборка:
    Libraries\     Qt и статические библиотеки
    ThirdParty\    rust, msys64, python, NuGet и инструменты
    out\           CMake-дерево сборки
    logs\          логи
    mod-test-out\  сборочный каталог тестов
    portable\      распакованная portable-копия (опционально)
  scripts\       локальные скрипты сборки
```

Upstream `Telegram\build\prepare\win.bat` и CMake ищут `Libraries` и
`ThirdParty` строго как `../Libraries` и `../ThirdParty` от исходника.
Поэтому `first_build.cmd` создаёт скрытые junction-ссылки
`desktop\Libraries -> desktop\deps\Libraries` и
`desktop\ThirdParty -> desktop\deps\ThirdParty` (через `mklink /J`).
Физически все файлы лежат в `deps`, в `tdesktop` ничего лишнего не
появляется.

Первый билд:

```powershell
D:\VibeGram\desktop\scripts\first_build.cmd <git-url>
```

Если `tdesktop` уже склонирован, URL можно не указывать. Скрипт при
необходимости клонирует репозиторий с сабмодулями в `desktop\tdesktop`,
создаёт `desktop\deps` и junction-ссылки, вызывает prepare, конфигурирует
CMake в `deps\out` и собирает Release `Telegram.exe`.

Остальные скрипты (`configure.cmd`, `dev_build.cmd`, `dev_run.cmd`,
`build_release.cmd`, `test_mod.cmd`) сами выбирают `deps`, если там уже есть
`out\CMakeCache.txt`; иначе работают со старой раскладкой в
`D:\VibeGram\desktop` (текущая рабочая сборка). Явное переопределение:

```powershell
$env:BUILD_ROOT = 'D:\VibeGram\desktop\deps'
$env:SOURCE_ROOT = 'D:\VibeGram\desktop\tdesktop'
D:\VibeGram\desktop\scripts\dev_run.cmd
```

Перенести уже собранное дерево `out` в `deps` без полной пересборки нельзя:
старые абсолютные пути зашиты в CMake-кэш и объектные файлы.

## Обновление по релизам Telegram

Ветка `dev` в форке идёт по релизным тегам Telegram Desktop (`v7.5.3`,
затем `v7.5.4`, …), а не по ежедневному `upstream/dev`. Чужие теги не
храним и не публикуем в форке: получаем только нужный релизный тег во
временный `FETCH_HEAD`.

```powershell
git fetch upstream refs/tags/v7.5.4   # подставить актуальный релиз
git merge FETCH_HEAD
```

После merge разрешить конфликты в `mod/` по `mod/ORIGINAL_CHANGES.md`,
при смене пинов зависимостей пересобрать нужные этапы
`Telegram\build\prepare\win.bat`, затем `configure.cmd`, `dev_build.cmd`
и `test_mod.cmd`. До следующего релиза ветка `dev` не подтягивает
промежуточные коммиты `upstream/dev`. Свои релизные метки, если понадобятся,
ставить с отдельным префиксом (`furrygram-*`), чтобы не пересекаться с
тегами upstream.
