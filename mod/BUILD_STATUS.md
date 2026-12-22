# BUILD STATUS — VibeGram (2026-12-20)

Новая корневая папка проекта: `D:\VibeGram` (без пробелов в пути).
Старые `D:\tdbuild`, `D:\tabuild` и наши файлы в
`C:\Users\towux\Documents\Default Project` удалены. Оба репозитория
чистые по `git status`; в исходниках только точечные хуки мода и папка
`mod/` (desktop), build-каталоги desktop вынесены за пределы репозитория.

## 1. Telegram Desktop 7.5.3 + мод `mod/accounts`

- **Исходник:** `D:\VibeGram\desktop\tdesktop` (ветка `mod`, коммит
  `33435dce94`, база — официальный `v7.5.3` `2ace1e8945`).
- **Мод:** `mod/accounts` + тонкие хуки в `main_domain.cpp`,
  `storage_domain.cpp`, `settings_information.cpp`,
  `premium_preview_box.cpp`, `tgw_storage.cpp`; документация —
  `mod/README.md`.
- **Зависимости:** `D:\VibeGram\desktop\Libraries` и
  `D:\VibeGram\desktop\ThirdParty` (уже собраны Debug+Release, скачивать
  ничего не нужно).
- **Сборочное дерево:** `D:\VibeGram\desktop\out` (физически здесь, не
  внутри исходника). Логи: `desktop\logs`.
- **Скрипты:**
  - `D:\VibeGram\desktop\scripts\build_release.cmd` — incremental
    Release-сборка. Перед сборкой запускает
    `scripts\disable_release_pdb.ps1`: официальный Release PDB превышает
    лимит MSVC (LNK1140), поэтому в сгенерированном `Telegram.vcxproj`
    выключается debug info только для Release. Исходники не правятся.
  - `scripts\build_debug.cmd` — Debug-сборка.
  - `scripts\configure.cmd` — повторная конфигурация CMake с `QT=6.12.1`
    и оригинальными ключами (после неё `build_release.cmd` сам применит
    PDB-патч к сгенерированному проекту).
- **Ключи API (оригинальные Telegram Desktop):**
  `TDESKTOP_API_ID=2040`, `TDESKTOP_API_HASH=b18441a1ff607e10a989891a5462e627`;
  `TDESKTOP_API_TEST=OFF`. Проверено в `out\Release\Telegram.exe`:
  строка `b18441a1ff607e10a989891a5462e627` присутствует, тестовой
  `344583e45741c457fe1862106095a5eb` нет; в `Telegram.vcxproj` —
  `TDESKTOP_API_ID=2040` и официальный hash.
- **Release exe:** `D:\VibeGram\desktop\out\Release\Telegram.exe` —
  278 233 600 байт, 2026-12-20 13:05:57, SHA-256
  `5AEA420AACB0A5ED221F8F27EAF1B12757A8EAB101D7FE70F2F755D5E8805B6C`
  (включает `mod/vibegram` — «VibeGram Settings» с официальным SVG-логотипом
  `https://telegram.org/img/t_logo.svg` через `QSvgRenderer`, пустым `title()` и
  исключением из верхней тени; preview-режим списка аккаунтов удалён).
  `Release\Telegram.pdb` не создаётся (GenerateDebugInformation=false в
  сгенерированном проекте).
- **Portable:** `D:\VibeGram\artifacts\desktop\td-portable-win-x64-7.5.3-mod.zip`
  — 93 698 916 байт (89,4 МиБ), SHA-256
  `07980AD0C330F2DAAD13AC450AAC5E6B486D4B25EA3451BE40B374C543FB7519`,
  `7z t` — `Everything is Ok`. Состав: `Telegram\Telegram.exe`,
  `Telegram\modules\x64\TelegramWidgetHelper.exe`,
  `Telegram\modules\x64\d3d\d3dcompiler_47.dll` (распакованная копия —
  `D:\VibeGram\desktop\portable\Telegram`).
- **Smoke-тест нового portable:** запуск с `-workdir` в изолированный
  `D:\VibeGram\desktop\smoke-profile-orig`: процесс жив, `responding=True`,
  окно `Telegram`, ~285 МБ RAM, создан `tdata`; процесс остановлен по PID.
- **Тест модуля:** `D:\VibeGram\desktop\mod-test-out\mod-test\mod\Debug\test_mod_accounts.exe`
  → `mod_accounts: all checks passed`.
- **Dev-режим:** `scripts\dev_run.cmd` / `scripts\dev_build.cmd` —
  инкрементальная сборка `out\Release\TelegramDev.exe` поверх готовых
  Release-объектов (`/DEBUG:FASTLINK` + `/INCREMENTAL`,
  `scripts\dev_link_profile.ps1`): правка `mod_vibegram.cpp` + линковка ≈ 11–15 сек
  после разового полного dev-link (~90 сек). Обычный `Telegram.exe` не
  затрагивается; `build_release.cmd` возвращает обычный Release-профиль.
  Подробности и ограничения:
  `D:\VibeGram\desktop\tdesktop\mod\DEV_WORKFLOW.md`. Debug-конфигурация
  не используется (первая сборка Debug упала с C1090 на compiler PDB > 2.5 ГБ).

## 2. Telegram Android 13.4.6 (7421)

- **Исходник:** `D:\VibeGram\android\Telegram-Android-13.4.6`
  (`master`, HEAD `4a0740dc2a41e53bbb563eee9dafdcf3999bb8d7`,
  «update to 13.4.6 (7421)»), `git status` чистый.
- **Ключи API (оригинальные Telegram Android):** в
  `TMessagesProj/src/main/java/org/telegram/messenger/BuildVars.java`:
  `APP_ID = 4`, `APP_HASH = "014b35b6184100b085b0d0572f9b5103"`.
  Именно с ними уже собран APK; для собственного публичного форка этот
  репозиторий требует заменить ключи/подпись/Firebase на свои.
  `AyuGram4A` (`rewrite`): в публичном репозитории `API_KEYS` отсутствует
  (в `.gitignore`), README для форков приводит пример
  `APP_ID=6, APP_HASH=eb06d4abfb49dc3eeb1aeb98ae0f581e`; это не официальные
  ключи TelegramMessenger.
- **Окружение:** JDK 21 Temurin, SDK
  `C:\Users\towux\AppData\Local\Android\Sdk`
  (`platforms;android-36`, `build-tools;36.0.0`,
  `ndk;27.2.12479018`, `ndk;28.2.13676358`, `cmake;3.22.1`),
  Gradle 9.9.2 wrapper, кэш в `C:\Users\towux\.gradle`.
- **Сборка и результат:** `D:\VibeGram\android\scripts\build_android.cmd`
  → `:TMessagesProj_App:assembleAfatDebug`. После переезда нативный CMake
  пересобран с нуля: `BUILD SUCCESSFUL in 19m 25s` (59 executed,
  264 up-to-date); кэш `.cxx` снова готов, последующие Java/Kotlin-правки
  должны идти быстро (ранее incremental был 24 с).
- **APK:** `D:\VibeGram\android\Telegram-Android-13.4.6\TMessagesProj_App\build\outputs\apk\afat\debug\app.apk`
  и копия
  `D:\VibeGram\artifacts\android\Telegram-Android-13.4.6-afatDebug.apk`
  — 150 435 266 байт, SHA-256
  `163D431886A3B178B292DF23D2AC863089CFA63CE7D2F2E80100E40963401112`.
  `aapt2`: `org.telegram.messenger.beta`, versionName `13.4.6`,
  versionCode `74219`, minSdk 23, targetSdk 36; `7z t` — OK.
- **Важные детали переноса/окружения:**
  - Сабмодуль `TMessagesProj/jni/tinyasr` (~2 ГБ) пропущен
    (`submodule...update=none`): сборка использует готовые
    `jni/prebuild/include/tinyasr` и `libtgrust.a`.
    Для пересборки Rust-бандла инициализируй его отдельно.
  - Восстановлены 6 пустых после переноса сабмодулей и 108 файлов,
    отслеживаемых суперпроектом (`pffft`, `rnnoise`, `crc32c`, `jni_zero`).
  - `TMessagesProj/jni/voip/CMakeLists.txt` создаёт symlink’и в
    `.cxx/.../webrtc_shims`. Они требуют прав администратора/Developer Mode:
    текущий `.cxx` собран успешно (права админа выданы). Если удалить
    `.cxx` и пересобирать без админа — CMake упадёт на
    `file failed to create symbolic link`; запускай `build_android.cmd`
    от администратора (Developer Mode сейчас выключен) либо заранее создай
    directory junction’ы в этих 10 путях для нужных ABI.
  - `local.properties` внутри исходника (в `.gitignore`) указывает на SDK.
  - `TMessagesProj_Modules/media`: sparse-checkout без
    `libraries/test_data/src/test/assets` (ограничение длины путей Windows).

## 3. Документы

- `D:\VibeGram\desktop\tdesktop\mod\PLAN.md` — план исследований и функций мода.
- `D:\VibeGram\desktop\tdesktop\mod\research\headless-linux-readonly.md` — разбор headless
  Linux read-only клиента, ToS Telegram API (ghost/read tampering запрещены
  п. 1.4), архитектуры TDLib vs форк tdesktop, архивирование удалений.
- `D:\VibeGram\desktop\tdesktop\mod\research\tdata-encryption-audit.md` — предварительный аудит
  passcode/tdata: app-lock в современном tdesktop шифрует данные (Argon2id/
  scrypt, open wrap удаляется); остаются реальные темы для мода (wallet-only
  пароль, вспомогательные файлы, защита только при выключенном клиенте).

## 4. Быстрый старт утром

- Desktop: редактировать `D:\VibeGram\desktop\tdesktop\mod\...` (или
  точечные хуки), затем `D:\VibeGram\desktop\scripts\build_release.cmd`.
- Android: редактировать `D:\VibeGram\android\Telegram-Android-13.4.6\...`,
  затем `D:\VibeGram\android\scripts\build_android.cmd` (при пересоздании
  `.cxx` — от администратора).
- Готовые артефакты: `D:\VibeGram\artifacts\desktop` и
  `D:\VibeGram\artifacts\android`.

## 5. Очистка и единая папка для новых сборок (2026-12-20)

- Удалён мусор из `D:\VibeGram\desktop`: все `out\**\Debug` (недособранный
  Debug, ~29.6 ГБ), сборочное дерево Qt `Libraries\win64\qt_6.12.1`
  (~32.2 ГБ; используется установленная `Qt-6.12.1`), старые `logs`,
  `mod-test-out` и кэш pacman — освобождено ~62.9 ГБ. Сборка проверена:
  `configure` + `dev_build` успешны, `TelegramDev.exe` на месте.
- `out\Release\tdata` — рабочий профиль, не удалять. `TelegramDev.pdb`/`.ilk`
  и `portable\` — не мусор (ускоряют dev-линк / распакованный артефакт).
- Текущая рабочая сборка остаётся в старой раскладке `D:\VibeGram\desktop`
  (перенос 60-ГБ `out` без полной пересборки невозможен).
- Для первой сборки с нуля исходники лежат в `D:\VibeGram\desktop\tdesktop`,
  а все зависимости, кэши и результат — в отдельной папке рядом:
  `D:\VibeGram\desktop\deps` (`Libraries`, `ThirdParty`, `out`, `logs`,
  `mod-test-out`). Чтобы upstream CMake/prepare нашли `Libraries` и
  `ThirdParty`, `first_build.cmd` создаёт скрытые junction-ссылки
  `desktop\Libraries -> deps\Libraries` и
  `desktop\ThirdParty -> deps\ThirdParty`; сами данные в `deps`.
  Запуск: `scripts\first_build.cmd <git-url>`; остальные скрипты автоматически
  выбирают `deps`, если там есть `out\CMakeCache.txt` (переопределение —
  `BUILD_ROOT` / `SOURCE_ROOT`; подробности — `DEV_WORKFLOW.md`).

## 6. Избирательное сохранение файлов удалёнок (2026-12-22)

- Ветка `dev` основана на релизном коммите `v7.5.3`
  (`2ace1e894515be4cf8c9e9c69347346404effe42`) из истории `upstream/dev`;
  обновляется только по релизным тегам Telegram, не по ежедневному
  `upstream/dev`.
- Новый модуль `mod/deletedsaver/`: чистая логика правил и JSON
  (`mod_deleted_saver_logic`), адаптер `config` (`mod_deleted_saver`), UI
  (`mod_deleted_saver_ui`), тест `mod/tests/test_deleted_saver.cpp`.
  Настройки — `config.message_history.deleted_file_saver_v1`, дефолты:
  все 4 категории включены, все 7 типов включены, режим `all`, списки пусты.
- В «Истории сообщений» блоки «Память», «Сохранение», «Сохранять файлы
  удалёнок» и «Отображение» разделены штатными горизонтальными
  `builder.addDivider()`. Блок «Сохранять файлы удалёнок»:
  «Личные чаты» (только обычные пользователи), «Боты» (только боты),
  «Группы», «Каналы»; раздельные клик по строке (открывает экран категории)
  и toggle. На экране категории — «Тип файла» (Фотографии, Видео, Голосовые
  = `Voice` + `VideoMessage`, GIF, Файлы, Аудио, Стикеры), «Всех / Никаких»,
  исключения как в `EditPrivacyBox` (два независимых списка `exclude`/`include`,
  пересечения убираются при сохранении), отдельный заголовок «Добавить
  исключения», действия «Никогда не сохранять» / «Всегда сохранять»;
  пояснительные подсказки на экранах скрыты, переключение режимов
  анимировано через `SlideWrap`.
- `SnapshotItem` в `mod/msghistory` для новых удалённых сообщений при запрете
  не копирует/не докачивает файл (`storage = None`, пустой `relativePath`),
  сама запись остаётся; ревизии не фильтруются. Старые `deleted_blobs` не
  удаляются.
- Проверено на ветке `dev` от `v7.5.3`: зависимости `Libraries/win64`
  возвращены к пинам тега (`tinyasr` `e034289`, `tdesktop_rust` пересобран);
  `dev_build.cmd` → `out\Release\TelegramDev.exe` (710 203 392 байт,
  2026-12-22 08:33:55, SHA-256
  `6098AD2B342D391923A9E0E543C29518AE4CF67D303D87F845F037165496B5F4`);
  ctest `mod` — 16/16; smoke-запуск в изолированном профиле — окно создано,
  процесс отвечает, профиль удалён. Ошибок компиляции/линковки нет.
- 2026-12-22 все 891 унаследованных тега upstream удалены из
  `furrygram/desktop` и локального репозитория; в форке остаётся только
  ветка `dev`. Следующий релизный тег подтягивается точечно в `FETCH_HEAD`
  для merge, без сохранения и публикации чужих тегов.
- После удаления пояснительных подсказок, переименования режимов в
  «Всех / Никаких», включения анимации `SlideWrap`, добавления разделителей
  между блоками главного экрана, заголовка «Добавить исключения» и
  переименования действий в «Никогда не сохранять» / «Всегда сохранять»:
  `dev_build.cmd` → `out\Release\TelegramDev.exe` (710 203 392 байт,
  2026-12-22 09:02:10, SHA-256
  `AC8B898BB682767DC11710CDD4EFC6E8EE174AC7CE6FC59C18BAB13D83D7C6F4`);
  ctest `mod` — 16/16; smoke-запуск в изолированном профиле успешен,
  профиль удалён.
- Строки категорий «Сохранять файлы удалёнок» получили синхронный hover
  основной части и тоггла (`SeparatedToggleHover` в `mod_deleted_saver_ui`):
  фон и текст подсвечиваются по всей ширине строки, клики остаются
  раздельными. `dev_build.cmd` → `out\Release\TelegramDev.exe`
  (710 203 392 байт, 2026-12-22 10:07:21, SHA-256
  `65D25711405A05C3BA5210B3B36AC31AC56D745FB234692047198278156FDCE1`);
  ctest `mod` — 16/16; smoke-запуск успешен, живой клиент проверен и закрыт.
