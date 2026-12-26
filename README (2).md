# Статистический анализ числовых выборок

Индивидуальный вариант rest-c. Обработчики находятся в src/modules/individual/task.hpp, расчётное ядро — в variant_mine.hpp, контрольные данные и проверки — в tests.hpp. В legacy/main.cpp сохранена исходная консольная версия. CMake собирает точку входа сервера.

## Запуск в Windows

Установите CMake и MSVC с поддержкой C++17. Откройте PowerShell в корне распакованного проекта. Проверено с генератором Visual Studio 18 2026 для x64 и системной winsqlite3.dll.

~~~powershell
cmake -S . -B build -A x64
cmake --build build --config Release
.\build\Release\rest_server.exe
~~~

Оставьте процесс запущенным. Во втором окне выполните команду curl.exe http://127.0.0.1:8080/health. Сервер создаёт data/rest.db в текущем рабочем каталоге. При новом старте сессии очищаются. Для работы в браузере откройте frontend/index.html, выберите вход, отправьте запрос и перейдите к пункту «Анализ выборки». Вставьте свои числа в массив sample и нажмите «Отправить».

## Контрольный запрос в PowerShell

~~~powershell
$api = 'http://127.0.0.1:8080/api/v1.1'
$login = '{"username":"user1","password":"user1"}' | curl.exe -sS -H 'Content-Type: application/json' --data-binary '@-' "$api/auth/login" | ConvertFrom-Json
$auth = "Authorization: Bearer $($login.token)"
'{"sample":[2,4,4,6,9]}' | curl.exe -i -H $auth -H 'Content-Type: application/json' --data-binary '@-' "$api/works/calc-individual"
curl.exe -i -H $auth "$api/works/history-individual?limit=1"
~~~

Входной объект содержит одно поле sample. Допустимы от 1 до 100000 конечных чисел с модулем до 1e150 включительно. Десятичный разделитель — точка. Ограничение тела HTTP составляет 8 МиБ. Сервер отвечает кодом 400 при ошибке данных, 401 при отсутствии действующей сессии, 403 при недостаточной роли, 413 при превышении лимита тела и 500 при внутренней ошибке.

Для примера сервер возвращает

~~~json
{"count":5,"sum":25,"mean":5,"minimum":2,"maximum":9,"range":7,"median":4,"modes":[4],"variance":5.6,"stddev":2.3664319132398464}
~~~

Дисперсия делится на n. Если все частоты равны единице, список мод пуст. История содержит только успешные расчёты текущего пользователя с меткой statistical_analysis. По умолчанию выдаются последние 20 записей.

## Проверки

Для запуска 20 тестов выберите вход под admin1/admin1, затем «20 тестов выборки». Через curl выполните вход как в примере выше с обеими строками admin1 и отправьте GET /api/v1.1/admin/run-tests-individual с полученным Bearer-токеном. Системные тесты доступны по /api/v1.1/admin/run-tests.

Интеграционный сценарий требует Python 3.10+ и curl.exe. Запустите сервер из новой пустой папки, чтобы тесты могли проверить состав истории с нуля. В другом терминале из корня проекта выполните

~~~powershell
python tests/http.py --expiry
python tests/extra.py
~~~

Первый сценарий ждёт 302 секунды для проверки истечения сессии. Без параметра --expiry эта проверка пропускается. Ответы сохраняются в test_results/http, выданные токены маскируются. Сценарий --base предназначен для исходного варианта ROI до интеграции.

# Описание проекта (REST-API C++ RBAC)

Проект собирается **без внешних зависимостей** (кроме SQLite) и работает
на Windows, Linux и macOS

[ТЗ для индивидуального выполнения](https://github.com/mal-corp/rest-c/blob/main/src/modules/individual/README.md)

---

## Возможности

- **Многопоточность** — `httplib` обрабатывает каждый запрос в отдельном
  потоке из пула.
- **Авторизация через Bearer-токены** — с ограниченным временем жизни
  (TTL Time to Live настраивается).
- **RBAC** — Role-Based Access Control, три роли: `user`, `admin`, `owner`. Доступ к защищённым
  эндпоинтам проверяется.
- **Безопасные пароли** — соль + Secure Hash Algorithm SHA-256. В БД пароли в открытом виде
  не хранятся.
- **SQL-защита** — Structured Query Language, все запросы параметризованы через `?` (нет
  SQL-инъекций).
- **JSON** — JavaScript Object Notation все ответы возвращаются в формате JSON.
- **Единый формат ошибок** — middleware перехватывает исключения и
  стандартизирует ответы.
- **CORS** — Cross-Origin Resource Sharing, браузерные клиенты (fetch/AJAX) работают из коробки.
- **Healthcheck** — `GET /health` для мониторинга.
- **Логирование** — каждый запрос пишется в консоль и в таблицу `logs`.

---

## Структура проекта

```
REST-API/
├── CMakeLists.txt                          Сборка
├── main.cpp                                Точка входа + middleware
├── README.md                               Этот файл
└── src/
    ├── json.hpp                            Сборка JSON-ответов
    ├── crypto.hpp                          SHA-256, пароли, токены
    ├── database.hpp                        Работа с SQLite + конфиг
    │
    ├── routes/
    │   ├── auth.hpp                        8 эндпоинтов авторизации
    │   └── public.hpp                      Счётчики, история, admin-эндпоинты
    │
    ├── modules/
    │   ├── example/
    │   │   └── stats.hpp                   Демо: статистика (как пример)
    │   └── individual/
    │       ├── task.hpp                    Маршруты анализа, истории и тестов
    │       ├── variant_mine.hpp            Статистика
    │       ├── tests.hpp                   20 проверок
    │       ├── variant_roi.hpp             Пример: ROMI/ROAS
    │       └── README.md                   ТЗ-Инструкция к выполнению
    │
    └── lib/
        ├── httplib.h                       Сторонний HTTP-движок
        └── sqlite_loader.hpp               Загрузчик SQLite
```


---

## Быстрый старт

### Windows (w64devkit)

Проект протестирован с портативным GCC-дистрибутивом
[w64devkit](https://github.com/skeeto/w64devkit/releases).

~~~powershell
cmake -S . -B build -A x64
cmake --build build --config Release
.\build\Release\rest_server.exe
~~~

### Linux (Ubuntu/Debian) 
[cmake](https://cmake.org/download/).

```bash
sudo apt update
sudo apt install -y build-essential cmake sqlite3 libsqlite3-dev

cd REST-API
cmake .
cmake --build .
./rest_server
```

### macOS

```bash
xcode-select --install
brew install cmake sqlite

cd REST-API
cmake .
cmake --build .
./rest_server
```

Успешный запуск:

```
=============================================
  Server running on http://localhost:8080
  Healthcheck: http://localhost:8080/health
=============================================
```

### Стартовые пользователи

При первом запуске создаются три аккаунта:

| Логин    | Пароль   | Роль    |
|----------|----------|---------|
| `owner1` | `owner1` | owner   |
| `admin1` | `admin1` | admin   |
| `user1`  | `user1`  | user    |


### Web-коллекция для тестирования и работы: `frontend\index.html`

---

## Безопасность

| Механизм | Реализация |
|----------|-----------|
| Хеширование паролей | Соль + SHA-256 (`<salt>$<hash>`) |
| Генерация токенов | `std::mt19937_64` + `std::random_device` |
| SQL-инъекции | Все запросы параметризованы через `?` |
| JSON-инъекции | Все строки проходят через `jesc()` |
| RBAC | Проверка роли в защищённых эндпоинтах |
| TTL токена | Сессии истекают через `TOKEN_TTL_SECONDS` |
| Многопоточность | Мьютекс `db_lock` на всех запросах к БД |
| Размер запроса | Ограничение 8 МиБ в `main.cpp` |

**Для продакшена дополнительно:**
- Использовать PBKDF2/bcrypt/argon2 вместо SHA-256.
- Настроить HTTPS (TLS).
- Разрешить CORS не для `*`, а для конкретных доменов.
- Ограничить rate-limit по IP.

---


## Тестирование

### Проверка SQL-инъекций

```bash
curl -X POST http://localhost:8080/api/v1.1/auth/login \
  -H "Content-Type: application/json" \
  -d '{"username":"'"'"' OR 1=1 --","password":"x"}'
# → 401 Invalid credentials (инъекция не проходит)
```

### Проверка RBAC

```bash
# Логин как обычный user
curl -X POST http://localhost:8080/api/v1.1/auth/login \
  -H "Content-Type: application/json" \
  -d '{"username":"user1","password":"user1"}'

# Попытка получить список пользователей — 403
curl http://localhost:8080/api/v1.1/auth/users \
  -H "Authorization: Bearer <USER_TOKEN>"
```


## Решение проблем

### `sqlite3.dll not found`

**Причина:** Windows не нашла SQLite.
**Решение:**
- Скачайте `sqlite3.dll` с https://www.sqlite.org/download.html
  (раздел **Precompiled Binaries for Windows**).
- Положите рядом с `rest_server.exe`.
- **Или** запустите на Windows 10/11 — подхватится встроенный
  `winsqlite3.dll` из `C:\Windows\System32`.

### `[ERROR] bind: Address already in use`

**Причина:** порт 8080 занят другим процессом.
**Решение:**

```powershell
Get-Process | Where-Object { $_.ProcessName -match "rest_server" }
Stop-Process -Name rest_server -Force
```

Или измените порт в `main.cpp`:

```cpp
svr.listen("0.0.0.0", 8081);
```

### 401 Unauthorized после логина

**Причины:**
1. Токен просрочен (по умолчанию 5 минут).
2. Сервер был перезапущен — таблица `sessions` очищается при старте.
3. В заголовке пропущен `Bearer `.

**Решение:** залогиньтесь заново, скопируйте свежий токен.

### 403 Forbidden на `/auth/users`

**Причина:** у текущего пользователя роль `user`, а не `admin`/`owner`.
**Решение:** залогиньтесь как `admin1` / `admin1`.


### Очистить базу

```powershell
# Остановите сервер, удалите файл, перезапустите
Remove-Item data\rest.db
.\rest_server.exe
```

При следующем запуске схема пересоздастся, стартовые пользователи
появятся снова.

---

## Лицензия

Учебный проект. Сторонние библиотеки:
- [`cpp-httplib`](https://github.com/yhirose/cpp-httplib) — MIT.
- [`SQLite`](https://sqlite.org) — Public Domain.