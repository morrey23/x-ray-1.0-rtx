# r5-smart-cover

`main` with a new fight of people and beasts, a new light of the R5 renderer and weather. Work in progress: it is played and measured, the balance is not finished. The lines `PROBE_*` that the scripts of `probe/covers` read are taken out by a commit of their own, revert it to measure.

- **Covers that nobody has marked.** A stalker finds a wall, a crate or a barrel by rays and takes a pose behind it: looks out, fires blindly, reloads, throws a grenade. `src/xrGame/smart_cover.cpp`, `gamedata/config/misc/smart_covers.ltx`, `ai_use_smart_covers` in the console.
- **Step by step:** [STEPS.md](STEPS.md) says where every feature came from, with its files and links to the commits, to take one of them into your own mod.
- **Squads.** Pincers, runs under covering fire, raids, a retreat by turns behind smoke. `src/xrGame/agent_plan_manager.cpp`.
- **Hunters.** Who is much stronger goes after the one who hides, from cover to cover; a novice runs from a master. `CAI_Stalker::hunts`.
- **Alarm.** Who notices an enemy and begins to fight tells everybody of his faction within 30 metres, the men of other squads too. Whoever is killed before that betrays nobody. Everybody has to find the enemy with his own eyes: who does not see him knows only about where he is, from the last cry, and up to 80 metres there is nothing but the alarm. `CAI_Stalker::tell_comrades`, `CMemoryManager::update_known_places`.
- **Ambush.** When the enemy is lost, one of the squad stays behind his wall, silent, and fires when the other one comes near or shows his back. The more experienced he is, the longer he bears it, up to a minute. `CAI_Stalker::update_ambush`.
- **Torch.** In the dark a torch behind his back gives you away for certain. `CAI_Stalker::notice_torch`.
- **Reloading.** Who is seen while he reloads goes on out of sight and loads on the way.
- **Ranks.** Everybody has his own numbers between a novice and a master: accuracy, reaction, fear, grenades, treatment. `[ranks_properties]` in `gamedata/config/creatures/game_relations.ltx`.
- **Weapons.** Every class keeps its distance; launchers of all kinds work in the hands of people, and no round is lost any more, for the player too.
- **Broken numbers in the physics.** A body whose place or speed is not a number met every triangle of the level in each step, and the game went at one frame a second. Now it is put back and named in the log. `CPHElement::PhDataUpdate`, `dBodyStateFinite`.
- **The wounded** limp, crawl, fire from the ground, pretend to be helpless and strike from behind, treat themselves; comrades drag them out of the fire. Enemies may finish a man who lies, every faction in its own way: `[communities_finishing]`.
- **Dashes.** Who has fired from one place long enough runs to another cover, sideways and firing from the hip. Big squads move several men at once.
- **Grenades** fly high or flat, over a wall, under a ceiling or to the corner behind which the enemy hides. The arm is drawn back once and the grenade leaves the hand: `CAI_Stalker::missile_delay`.
- **Stealth.** Light, dark and torches count, people steal up from one dark place to the next.
- **Things.** A barrel is kicked to the enemy and fired at when it has come to him, crates are kicked at him too, a man climbs on a crate from the dogs. `src/xrGame/ai/stalker/ai_stalker_things.cpp`.
- **Beasts.** A bloodsucker seizes the player and carries people off, a giant leaps, a chimera threatens, packs hunt together.
- **Smoke and blood.** The smoke of shots and of grenades is a volume and hides people from each other; the fire of a blast is a volume too, it cools down and turns into smoke; a blast tears a body. `src/xrEngine/Wind.cpp`, `gamedata/shaders/r5/smoke_view.cs`.

## Light and weather (the R5 renderer, rays on DX12)

- **A grey day has light.** The clouds that are seen shine on the land, more from the side where the sun hides, so that things have a light side and a soft shadow, up to the sunset. `gamedata/shaders/r5/found.h`.
- **The light is remembered in the world** and not only on the screen: it stays when the eye turns and goes on from wall to wall. `gamedata/shaders/r5/spots.h`, `spots_gather.cs`.
- **The eye** gets used to light fast and to dark slowly. `post_adapt.cs`.
- **Fog, a volume.** A morning without a sun has a fog, every day another one: up to the belt or so thick that nothing is seen. After a hot day the smoke of a far fire may come. A heavy rain hides the land. It does not go under a roof, and people see no better in it than the player. `src/xrEngine/Fog.cpp`; `fog_kind` in the console chooses it: -1 as the day wants, 0 none, 1 low, 2 thick, 3 fire, 4 rain, 5 the stale air of a cellar.
- **Fire.** A campfire or a barrel lights the walls around it, brighter and warmer than the lamp that the game has for it; the light trembles and the shadows with it, and the smoke is a volume. `CRayTracer::IsFlame`, `CZoneCampfire::shedule_Update`.
- **Cellars.** Where no sky is seen the air is stale: thicker at the floor, with motes of dust that flash under a lamp. It comes in some seconds, while one goes down. `CEffect_Fog`, `get_motes` in `combine.cs`.
- **Damp walls.** Stone, concrete and plaster have wet streaks and stains, and what is around shows in them, under a roof more than in the open. Tiles mirror the room, the old paint of a car catches the light. `get_damp` in `gamedata/shaders/r5/mirror_rays.cs`, `surface.h`.
- **Wind.** On a grey day gusts go over the grass, the light and dark of the clouds over the hills, every branch swings by itself. After a rain drops hang on the grass.
- **Crows** sit on trees, roofs and poles and fly off when somebody comes near or fires. `src/xrGame/ai/crow`, `crow_sit` in the console says how often, from 0 to 1.
- **The options** know both renderers, R4 (DX11) and R5 (rays, DX12). The advanced page shows what the chosen one really has, the sliders say their numbers, and the five presets set R5 too. R4 keeps the settings of R5, so nothing is lost by a change. `gamedata/scripts/ui_mm_opt_video_adv.script`, `gamedata/config/ui/ui_mm_opt.xml`, `gamedata/config/rspec_*.ltx`.

## Animations

The library of the stalkers `gamedata/meshes/actors/stalker_animation.omf` is the one of Shadow of Chernobyl with motions of Call of Pripyat and with our own: the roll, the jump, the crawl, the fire from the ground, the treatment. The bloodsucker has the motions of the swamp one. The scripts that have made them are in `probe/anims`.

`probe/covers` holds the scenes and the measures: `arena.sh`, `military.sh`, `duels.sh`.

---

# r5-smart-cover (по-русски)

`main`, новый бой людей и зверей, новый свет рендера R5 и погода. Работа не закончена: в неё играют и её измеряют, баланс ещё не подогнан. Строки `PROBE_*`, которые читают скрипты из `probe/covers`, убраны отдельным коммитом: чтобы мерить, его нужно откатить.

- **Укрытия без разметки.** Сталкер сам находит лучами стену, ящик или бочку и встаёт в позу: выглядывает, стреляет вслепую, перезаряжается, бросает гранату.
- **По шагам:** в [STEPS.md](STEPS.md) написано, откуда какая фича, с файлами и ссылками на коммиты, чтобы забрать её в свой мод.
- **Отряды.** Клещи, перебежки под прикрытием, налёты, отход по очереди за дымом.
- **Охота.** Кто намного сильнее, сам идёт за тем, кто прячется, от укрытия к укрытию. Новичок от мастера убегает.
- **Тревога.** Кто заметил врага и вступил в бой, сообщает о нём всем своим в 30 метрах, и чужим отрядам тоже. Если убрать его раньше, остальные ничего не узнают. Найти врага каждый должен своими глазами: кто его не видит, знает только примерное место из последнего крика, а до 80 метров слышна одна тревога.
- **Засада.** Когда врага потеряли, один из отряда молча остаётся за стеной и стреляет, если тот подошёл близко или прошёл мимо и показал спину. Чем опытнее, тем дольше выжидает, до минуты.
- **Фонарик.** В темноте свет фонарика из-за спины выдаёт наверняка.
- **Перезарядка.** Кого видно во время перезарядки, тот уходит с глаз и перезаряжается на ходу.
- **Ранги.** У каждого свои числа между новичком и мастером: меткость, реакция, страх, гранаты, лечение. Раздел `[ranks_properties]` в `game_relations.ltx`.
- **Оружие.** Каждый класс держит свою дистанцию. Все гранатомёты работают в руках у людей, заряд больше не теряется, у игрока тоже.
- **Сломанные числа в физике.** Вещь, у которой место или скорость «не число», каждый шаг сталкивалась со всем уровнем, и игра шла один кадр в секунду. Теперь она возвращается на место, а её имя пишется в журнал.
- **Раненые** хромают, ползут, отстреливаются лёжа, притворяются беспомощными и бьют в спину, лечатся; товарищи вытаскивают их из-под огня. Лежачего могут добить, у каждой группировки свой нрав.
- **Рывки.** Отстрелялся с одного места — бежит боком в другое укрытие и стреляет от бедра. В большом отряде перебегают сразу несколько человек.
- **Гранаты** летят навесом или настильно, через стену, под потолком или к углу, за которым прячется враг. Замах один, граната вылетает из руки.
- **Скрытность.** Свет, темнота и фонарики имеют значение, подкрадываются от одного тёмного места к другому.
- **Вещи.** Бочку пинают к врагу и стреляют по ней, когда она докатилась. Ящиками тоже бьют, от собак залезают на ящик.
- **Звери.** Кровосос хватает игрока и утаскивает людей, псевдогигант прыгает, химера угрожает, стаи охотятся вместе.
- **Дым и кровь.** Дым выстрелов и гранат объёмный и скрывает людей друг от друга. Огонь взрыва тоже объёмный, он остывает и становится дымом. Взрыв рвёт тело.

**Свет и погода (рендер R5, лучи на DX12)**

- **В пасмурный день есть свет.** Землю освещают те облака, которые видно на небе, сильнее с той стороны, где спряталось солнце. У вещей появились светлая сторона и мягкая тень, и так до самого заката.
- **Свет запоминается в мире,** а не только на экране: он не меняется, когда поворачиваешь голову, и переходит со стены на стену.
- **Глаз** привыкает к свету быстро, к темноте медленно.
- **Туман объёмный.** Утром без солнца он есть всегда и каждый день свой: по пояс или такой, что ничего не видно. После жаркого дня может прийти дым далёкого пожара. Ливень закрывает даль. Под крышу туман не заходит, а люди видят в нём не лучше игрока. Команда `fog_kind` в консоли выбирает его: -1 по погоде, 0 нет, 1 низкий, 2 густой, 3 пожар, 4 ливень, 5 воздух подвала.
- **Огонь.** Костёр или бочка освещает стены вокруг, ярче и теплее, чем игровая лампа на этом месте. Свет дрожит, тени вместе с ним, дым объёмный.
- **Подвалы.** Где не видно неба, воздух затхлый: гуще у пола, с пылинками, которые вспыхивают под лампой. Он появляется за несколько секунд, пока спускаешься.
- **Сырые стены.** На камне, бетоне и штукатурке есть мокрые потёки и пятна, в них отражается то, что вокруг, под крышей сильнее, чем на улице. Кафель отражает комнату, старая краска машин ловит свет.
- **Ветер.** В пасмурный день по траве идут порывы, по холмам — свет и тень туч, каждая ветка качается сама. После дождя на траве висят капли.
- **Вороны** сидят на деревьях, крышах и столбах и улетают, когда кто-то подходит или стреляет. Команда `crow_sit` задаёт, как часто, от 0 до 1.
- **Меню настроек** знает оба рендера, R4 (DX11) и R5 (лучи, DX12). На странице «Расширенные» видно только то, что у выбранного рендера действительно работает, рядом с ползунками стоят числа, а пять пресетов настраивают и R5. R4 хранит настройки R5, при переключении ничего не теряется.

**Анимации.** Библиотека сталкеров `gamedata/meshes/actors/stalker_animation.omf` — это библиотека «Теней Чернобыля» с движениями из «Зова Припяти» и с нашими: кувырок, прыжок, ползание, стрельба лёжа, лечение. У кровососа движения болотного. Скрипты, которыми они собраны, лежат в `probe/anims`.
