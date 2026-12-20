# Headless Linux read-only клиент под tdesktop: исследование

Дата: 2026-12-20. Статус: предварительное исследование, без реализации и без
использования боевых аккаунтов. Исходник для сверки: официальный tdesktop
`v7.5.3` в `tdesktop-v7.5.3`. Документ — не юридическое заключение и не
гарантия «нулевого» риска бана.

## 1. Главный вывод

1. **Гарантировать «минимальный шанс бана» нельзя.** Telegram не публикует
   правил анти-спам/анти-фрод системы; исход определяется поведением
   аккаунта, жалобами, паттернами API и соблюдением правил. Совпадение
   `device_model`/`system_version` с tdesktop — только верхний слой
   наблюдаемых данных, а не пропуск в «доверенные клиенты».
2. **Официальные правила Telegram API прямо запрещают часть задуманного.**
   [Telegram API Terms of Service](https://core.telegram.org/api/terms), п.
   1.4: запрещено вмешательство в базовые функции, включая «tampering with
   the 'read' statuses of messages (e.g. implementing a 'ghost mode')»,
   подавление online/typing и недопущение исчезновения self-destructing
   content. П. 1.5 дополнительно ограничивает агрегацию данных для
   AI/ML-scraping. П. 2.1–2.3 требуют собственный `api_id`, прозрачность
   (пользователь должен знать, что приложение использует Telegram API) и
   запрещают называть приложение «Telegram» без пометки Unofficial и
   использовать официальный логотип. Условия могут привести к отключению
   доступа к API (п. 4.2), а не только к «тихому бану».
3. **Read-only сам по себе не делает клиент «невидимым».** Чтение в
   tdesktop — это сетевые действия: `messages.readHistory`/
   `channels.readHistory`, `readMessageContents`, `stories.readStories`,
   обновление online-статуса и, при наборе, `messages.setTyping`. Подавление
   этих запросов ради «невидимости» — ровно то, что ToS 1.4 называет
   нарушением. Обычный read-only архиватор должен вести себя как нормальный
   клиент (отправлять receipt'ы) либо использовать официальные механики
   экспорта, а не ghost-режим.
4. **Рекомендуемая техническая база для легального headless-архиватора —
   официальный TDLib** (headless-демон на Linux, собственный `api_id`,
   постоянное зашифрованное хранилище, один стабильный сеанс, аккуратные
   лимиты). Форк tdesktop без GUI имеет смысл только если нужна
   побайтовая/протокольная близость к tdesktop и вы готовы сопровождать
   форк; выдавать его за официальный tdesktop всё равно нельзя по ToS 2.2–2.3.
5. **Собирать «историю входов людей» через API нельзя.** Сервер отдаёт
   только ваши собственные авторизации/сессии (`account.getAuthorizations`
   и т.п.) и уведомления о входах в ваш аккаунт. Чужие входы, приватные
   статусы и полная история online других пользователей не предоставляются.
   Наблюдение за `status` других людей ограничено их privacy settings и
   доступно только в момент наблюдения; это не «история входов».

## 2. Что именно видит сервер Telegram

### 2.1. Поля `initConnection`

В TL-схеме tdesktop `v7.5.3` (`Telegram/SourceFiles/mtproto/scheme/api.tl`)
запрос инициализации соединения содержит:

- `api_id`, `device_model`, `system_version`, `app_version`;
- `system_lang_code`, `lang_pack`, `lang_code`;
- `proxy` (если используется MTProto-прокси);
- `params` — JSON-объект; в tdesktop сейчас передаётся `tz_offset`
  (смещение часового пояса, округлённое до 15 минут);
- далее — первый запрос сессии.

Это видно в `MTPInitConnection` в
`Telegram/SourceFiles/mtproto/session_private.cpp` (функция
`SessionPrivate::prepareInitParams`) и в `MTP::Instance::Fields`. Поля
`api_id`, `api_hash` также участвуют в `auth.sendCode` и других запросах
авторизации.

### 2.2. Откуда tdesktop берёт `device_model` и `system_version` на Linux

`Main::Account::startMtp` (`Telegram/SourceFiles/main/main_account.cpp`)
заполняет `fields.deviceModel = Platform::DeviceModelPretty()` и
`fields.systemVersion = Platform::SystemVersionPretty()`.

В `Telegram/lib_base/base/platform/linux/base_info_linux.cpp`:

- `DeviceModelPretty()` читает `/sys/class/dmi/id/product_name`,
  `product_family`, `board_name`, `chassis_type`, приводит модель к
  «человеческому» виду; если DMI не даёт модели, пробует
  `systemd-detect-virt` и тип корпуса;
- `SystemVersionPretty()` собирает строку из `uname().sysname` (на Linux
  без release ядра), desktop environment или window manager, признака
  `Wayland`/`Xwayland`/`X11`, имени и версии libc и т.п.

Следствие: headless-сборка без X11/Wayland и DE даст в `system_version`
другую строку, даже если остальные поля подставлены вручную. В списке
«Активные сеансы» Telegram эти данные показываются пользователю.

### 2.3. `app_version`

`ComputeAppVersion()` в `session_private.cpp` берёт `AppVersionStr`, на
Linux добавляет архитектуру сборки (`QSysInfo::buildCpuArchitecture()`), а
для Flatpak/Snap/Store-сборок — соответствующий суффикс. Headless-форк,
собранный из того же тега и тем же способом, получит близкую строку версии;
сторонний клиент на TDLib должен передать `application_version` в
`setTdlibParameters` сам.

### 2.4. Что видно за пределами `initConnection`

- IP-адрес, ASN/геолокация, стабильность соединения, TLS/прокси-параметры;
- установленная сессия и её авторизация (включая `api_id`, `app_name`,
  `app_version`, `device_model`, `platform`, `system_version`, IP и
  регион в объекте `Authorization`, см. `api.tl`);
- активность: какие чаты и когда читаются, запросы истории/медиа,
  `account.updateStatus`, `messages.setTyping`, реакции, отправка
  сообщений (в строгом read-only их не должно быть);
- паттерны запросов: массовое чтение, перебор истории, параллельные сессии,
  частые переподключения, игнорирование `FLOOD_WAIT`, нетипичные интервалы.

Официальный TDLib принимает параметры через `setTdlibParameters`
(`database_directory`, `files_directory`, `database_encryption_key`,
`use_file_database`, `use_chat_info_database`, `use_message_database`,
`use_secret_chats`, `api_id`, `api_hash`, `system_language_code`,
`device_model`, `system_version`, `application_version`) — это следует из
официальной документации TDLib `setTdlibParameters`.

## 3. Read-only — это не «ничего не отправлять»

В tdesktop `v7.5.3` чтение устроено так:

- `Histories::sendReadRequest` (`data/data_histories.cpp`) отправляет
  `messages.readHistory` для личных чатов или `channels.readHistory` для
  каналов;
- `ApiWrap::markContentsRead` (`apiwrap.cpp`) отправляет
  `messages.readMessageContents` / `channels.readMessageContents` для
  отметки содержимого (например, реакций/опросов/упоминаний);
- `data_stories.cpp` вызывает `stories.readStories`;
- `Updates::updateOnline` (`api/api_updates.cpp`) управляет
  `account.updateStatus(offline=...)` по таймеру `onlineUpdatePeriod`
  (по умолчанию 120000 мс) и `offlineIdleTimeout` (30000 мс) из серверного
  конфига; активный GUI-клиент периодически подтверждает online;
- набор текста идёт через `messages.setTyping` (`api_send_progress.cpp`).

Headless-архиватор может минимизировать побочные эффекты организационно:
не открывать чаты в UI-смысле, забирать историю через `messages.getHistory`/
`channels.getHistory` и updates, не набирать текст, не отправлять реакции.
Но **подавление receipt'ов/online ради скрытности** — это уже изменение
базового поведения (ToS 1.4), а не безобидная оптимизация. Нужно выбрать:
(а) честный клиент, который читает и отправляет штатные receipt'ы, или
(б) нарушающий ToS ghost-режим с соответствующим риском для аккаунта и
доступа к API. Второй вариант не следует называть «минимальным риском».

## 4. Сравнение архитектур headless-клиента

| Вариант | Плюсы | Минусы | Риск/вывод |
|---|---|---|---|
| **TDLib headless-демон** (C++/Rust/Go/Python-обёртка через `tdjson`, systemd) | Официальная библиотека Telegram; сама ведёт MTProto, ключи, обновления, файлы, БД; кроссплатформенность и Linux; проще обновлять; можно задать `database_encryption_key` | Это не tdesktop: другой клиентский стек и метаданные; нужно реализовать сбор истории, удалений, ретраи, лимиты; часть «оригинального» поведения надо повторять | **Рекомендуется для легального read-only архиватора** при собственном `api_id` и соблюдении ToS |
| **Форк tdesktop без GUI** (offscreen Qt/`Xvfb`, свой `main`, использовать `MTP::Instance`, `Data::Session`, TL-схему) | Максимально близкий к оригиналу сетевой стек, TL-схема, обработка updates и формат сессии; переиспользует моды | Тяжёлый Qt-рантайм; надо вырезать окно/UI, но сохранить цикл событий; обновления upstream требуют merge; всё равно нельзя выдавать за официальный tdesktop по ToS 2.2–2.3 | Оправдан, если критична именно совместимость с tdesktop-модом/его хуками; не «серебряная пуля» от бана |
| **Собственный MTProto-клиент** | Полный контроль | Долгое сопровождение слоёв TL, ошибок шифрования, updates, файлов; легко получить отличимый fingerprint и уязвимости | Не рекомендуется |
| **Неофициальные готовые userbot-библиотеки** | Быстрый старт | Сторонний код, задержки с TL-слоями, свои fingerprint'ы и ограничения; выше шанс нарушить ToS/политику | Для прототипа только с пониманием рисков; проверять поддержку и лицензию |

Важно: TDLib — официальная библиотека, но ToS 2.1 всё равно требует
**собственный `api_id`** для вашего приложения. Нельзя переиспользовать
`api_id`/секреты официального tdesktop или выдавать своё приложение за него.

## 5. Архив сообщений, удаления и «история входов»

### 5.1. Что технически можно архивировать

После авторизации клиент получает обновления: новые сообщения
(`updateNewMessage`, `updateNewChannelMessage`), редактирования
(`updateEditMessage`, `updateEditChannelMessage`), удаления
(`updateDeleteMessages`, `updateDeleteChannelMessages`), изменения
реакций и т.п. Архиватор должен:

- сохранять сообщения/медиа/подписи/альбомы/сущности в локальную БД **до**
  их удаления; после удаления сервер уже не отдаёт содержимое;
- корректно обрабатывать `pts`/`qts` и пропуски обновлений (особенно в
  каналах): при разрыве — `updates.getChannelDifference`/`updates.getDifference`
  или повторная загрузка истории, иначе в архиве будут дыры;
- различать редактирование и удаление, не выдавать старую версию за
  актуальную без пометки;
- помнить, что медиа и self-destructing content имеют TTL и могут быть
  недоступны при повторной загрузке; хранение исчезающего контента после
  истечения срока противоречит ToS 1.4;
- не пытаться получить уже удалённое до первого запуска архиватора — API
  этого не позволяет (кроме собственных локальных копий/экспорта).

### 5.2. Про «историю входов людей»

- Свои активные сеансы и историю собственных авторизаций можно смотреть
  через официальные средства и `account.getAuthorizations`; уведомления о
  новых входах в **свой** аккаунт приходят от сервисного аккаунта Telegram.
- API не предоставляет чужие входы, пароли, IP-историю или полную историю
  online других пользователей. `status`/`last seen` других людей видны
  только по их privacy settings и только в момент запроса (с ограничениями
  и задержками), а не как архив «кто когда заходил».
- Массовое отслеживание статусов/активности людей — плохая идея и с точки
  зрения ToS/приватности, и с точки зрения бана: выглядит как слежка/бот.

## 6. Как снижать риск, не обманывая Telegram

Если нужен **легальный** headless-архиватор своего аккаунта:

1. Свой `api_id`/`api_hash`; отдельный тестовый аккаунт для разработки;
   2FA и резервные коды; не коммитить ключи.
2. Один процесс/сессия на аккаунт; постоянный каталог БД и ключей; не
   создавать параллельные «фермы» сессий и не пересоздавать auth key без
   причины. При обновлении TDLib мигрировать БД штатно.
3. Уважать `FLOOD_WAIT` (экспоненциальная задержка, не долбить запрос
   повторно), лимиты истории/медиа, ограничения на количество запросов.
4. Стабильная сеть/IP; без прыжков между дата-центрами и прокси каждые
   минуты. Прокси — только если действительно нужен, с постоянной
   конфигурацией.
5. Никаких массовых рассылок, вступлений, реакций, спама и автоматических
   действий от имени пользователя. Read-only должен быть read-only и на
   уровне кода (нет вызовов send/edit/join), а не только по замыслу.
6. Не подавлять receipt'ы/online втихаря и не обходить self-destruct; если
   нужна «невидимость» — это отдельный продуктовый риск нарушения ToS.
7. Логи без секретов и текстов сообщений; шифрование локальной БД
   (`database_encryption_key`), бэкапы ключей, ограничение доступа к
   серверу (firewall, SSH-ключи, отдельный пользователь, systemd sandbox).
8. Не выдавать приложение за официальный tdesktop: собственное имя без
   слова Telegram, свой логотип, явное указание, что это клиент Telegram API.

## 7. Что проверить дальше (без боевых аккаунтов)

1. Поднять в тестовом каталоге Linux TDLib-демон (headless) и зафиксировать
   параметры `setTdlibParameters`; отдельно зафиксировать, какие поля
   `initConnection` он отправляет (по исходникам TDLib/логу тестового
   прокси).
2. Собрать tdesktop под `Xvfb`/offscreen и сравнить его `initConnection` и
   запись `Authorization` в «Активных сеансах» с TDLib-демоном. Цель —
   таблица различий, а не немедленная маскировка.
3. На тестовом аккаунте с двумя своими сессиями проверить:
   - какие receipt-запросы уходят при чтении истории через API-уровень;
   - как обновления удалений/редактирований приходят в каналах при обрыве
     связи и как их закрывает `getChannelDifference`;
   - что показывает «Активные сеансы» для каждого варианта.
4. По результатам выбрать: TDLib-демон или tdesktop-headless. Реализацию
   начинать только после письменного решения по ToS-рискам (ghost/read
   tampering и self-destruct preservation — запрещены правилами API).

## 8. Источники

- Telegram API Terms of Service — https://core.telegram.org/api/terms
  (ключевые пункты 1.4, 1.5, 2.1–2.4, 4.2; получено 2026-12-20).
- TDLib: README — https://github.com/tdlib/td ; описание
  `setTdlibParameters` — https://core.telegram.org/tdlib/docs/classtd_1_1td__api_1_1set_tdlib_parameters.html ;
  список опций — https://core.telegram.org/tdlib/options .
- tdesktop `v7.5.3` (локально `tdesktop-v7.5.3`):
  `Telegram/SourceFiles/mtproto/scheme/api.tl` (`initConnection`,
  `Authorization`), `mtproto/session_private.cpp` (`MTPInitConnection`,
  `prepareInitParams`, `ComputeAppVersion`), `main/main_account.cpp`
  (`startMtp`), `lib_base/base/platform/linux/base_info_linux.cpp`,
  `api/api_updates.cpp` (`updateOnline`), `data/data_histories.cpp`,
  `apiwrap.cpp`, `data/data_stories.cpp`, `api/api_send_progress.cpp`.
- Официальный Telegram Android README (требования к сборке и API id):
  https://github.com/TelegramMessenger/Telegram-Android .
