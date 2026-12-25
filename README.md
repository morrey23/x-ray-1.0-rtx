# X-Ray 1.0 RTX

An experimental playground on the engine of **S.T.A.L.K.E.R.: Shadow of Chernobyl**: 64 bits, a DirectX 12 renderer that finds its light by ray tracing, wind, and a small server that lets tools look into the running game. It is made for fun and for trying things out, not as a finished mod. Expect bugs.

[По-русски ниже](#по-русски)

## What is in it

- **R5**, a renderer on DirectX 12 and DXR: shadows of the sun and of lamps, light given back by surfaces, reflections, light in the haze and on smoke. No shadow maps, no Direct3D 11.
- **R4**, the DirectX 11 renderer, still works. The older renderers, the 32-bit build and the editors are gone.
- Wind that bends trees and grass, carries dust and leaves, moves water and drives rain. It follows the weather.
- An interface from Call of Pripyat, with the indicators redrawn in the style of Shadow of Chernobyl.
- An [MCP](https://modelcontextprotocol.io) server inside the engine: console commands, the log, statistics, screenshots. It listens on `127.0.0.1:3737` only, whenever the game runs.

## What you need

- Your own copy of Shadow of Chernobyl. **The archives of the game (`gamedata.db*`) are not in this repository**, and nothing starts without them.
- Windows 10 or later, x64. For R5 a graphics card and a driver with DXR 1.1. It has been tried on one NVIDIA card only.
- Visual Studio 2022 with C++ (v143) and a Windows 10/11 SDK.

## How to start

1. `setup.cmd "D:\Games\S.T.A.L.K.E.R. Shadow of Chernobyl"` brings the archives here. On the same drive they are hard links and take no space, otherwise 5.6 GB are copied. Your game folder is only read.
2. Build `engine.sln`, Release, x64.
3. `play_r5.cmd` for ray tracing, `play_r4.cmd` for DirectX 11. The first start takes longer: the shaders are compiled then. It begins at 1024x768, the options change that.

Settings, saves and logs go to `_appdata_` in this folder. Your saves of the original game are not touched.

Some things to try in the console: `wind_speed 15`, `r5_sun_size 2`, `r5_air_haze 3`, `r5_scene_height 1080`, `r5_rays_time`. `node mcp.js` lists the tools of the server.

## Where things are

| Folder | |
|---|---|
| `src/Layers/xrRenderPC_R5` | the ray tracing renderer, a frame begins in `r5_R_render.cpp` |
| `gamedata/shaders/r5` | its shaders |
| `src/xrEngine/mcpServer.cpp` | the MCP server |
| `gamedata` | resources that lie over the archives of the game |

## Where it comes from

The engine and the resources of the game belong to GSC Game World. This is a non-commercial fan project, it is not connected with GSC and gives no licence to their work. It stands on a community build of 2018 that brought DirectX 10/11 and the interface of Call of Pripyat to Shadow of Chernobyl. R5 has also been offered to [OpenXRay](https://github.com/OpenXRay/xray-16/pull/2244).

---

## По-русски

Экспериментальный полигон на движке **S.T.A.L.K.E.R.: Тень Чернобыля**: 64 бита, рендер на DirectX 12 с трассировкой лучей, ветер и небольшой сервер, через который можно заглянуть в запущенную игру. Сделано для интереса и проб, это не готовый мод. Ошибки будут.

### Что внутри

- **R5** — рендер на DirectX 12 и DXR: тени солнца и ламп, отражённый от поверхностей свет, отражения, свет в дымке и на дыму. Карт теней и Direct3D 11 в нём нет.
- **R4** — рендер на DirectX 11, работает как раньше. Старые рендеры, 32-битная сборка и редакторы убраны.
- Ветер: качает деревья и траву, несёт пыль и листья, гонит волны и косит дождь. Зависит от погоды.
- Интерфейс из «Зова Припяти», индикаторы перерисованы в стиле «Тени Чернобыля».
- [MCP](https://modelcontextprotocol.io)-сервер внутри движка: консоль, лог, статистика, снимки экрана. Работает, пока запущена игра, и слушает только `127.0.0.1:3737`.

### Что нужно

- Своя копия «Тени Чернобыля». **Архивов игры (`gamedata.db*`) в репозитории нет**, без них ничего не запустится.
- Windows 10 или новее, x64. Для R5 — видеокарта и драйвер с DXR 1.1. Проверялось только на одной карте NVIDIA.
- Visual Studio 2022 с C++ (v143) и Windows 10/11 SDK.

### Как запустить

1. `setup.cmd "D:\Games\S.T.A.L.K.E.R. Shadow of Chernobyl"` подключит архивы. На том же диске это жёсткие ссылки, места они не занимают; с другого диска скопируется 5,6 ГБ. Папка с игрой только читается.
2. Собрать `engine.sln`, Release, x64.
3. `play_r5.cmd` — трассировка лучей, `play_r4.cmd` — DirectX 11. Первый запуск дольше: компилируются шейдеры. Начальное разрешение 1024x768, меняется в настройках.

Настройки, сохранения и логи лежат здесь же, в `_appdata_`. Сохранения обычной игры не затрагиваются.

Что попробовать в консоли: `wind_speed 15`, `r5_sun_size 2`, `r5_air_haze 3`, `r5_scene_height 1080`, `r5_rays_time`. `node mcp.js` покажет инструменты сервера.

### Откуда это

Движок и ресурсы игры принадлежат GSC Game World. Это некоммерческий фанатский проект, с GSC он не связан и прав на их работу не даёт. В основе — любительская сборка 2018 года, которая принесла в «Тень Чернобыля» DirectX 10/11 и интерфейс «Зова Припяти». R5 предложен и в [OpenXRay](https://github.com/OpenXRay/xray-16/pull/2244).
