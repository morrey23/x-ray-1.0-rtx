# r5-smart-cover

`main` with a new fight of people and beasts, a new light of the R5 renderer and weather. Work in progress: it is played and measured, the balance is not finished. The lines `PROBE_*` that the scripts of `probe/covers` read are taken out by a commit of their own, revert it to measure.

- **Covers that nobody has marked.** A stalker finds a wall, a crate or a barrel by rays and takes a pose behind it: looks out, fires blindly, reloads, throws a grenade. `src/xrGame/smart_cover.cpp`, `gamedata/config/misc/smart_covers.ltx`, `ai_use_smart_covers` in the console.
- **He comes to his cover and stays there.** Another enemy or another eye does not turn him back halfway, only walls that a pose fits to are looked at, and from a corner he holds the street when the enemy is behind a house. `CAI_Stalker::find_best_smart_cover`, `update_best_cover_actuality`, `loophole::can_watch`, `smart_cover::has_wall`.
- **Step by step:** [STEPS.md](STEPS.md) says where every feature came from, with its files and links to the commits, to take one of them into your own mod.
- **Squads.** Pincers, runs under covering fire, raids, a retreat by turns behind smoke. `src/xrGame/agent_plan_manager.cpp`.
- **Nobody waits for ever.** Somebody always goes to look for a lost enemy: the healthy riflemen, then the snipers and the gunners, then those who limp (`CAgentPlanManager::detour_mask`). The wounded gets his breath back where nobody sees him (`CAI_Stalker::update_wound_recovery`), and with a pistol in his hand a man comes nearer.
- **Hunters.** Who is much stronger goes after the one who hides, from cover to cover; a novice runs from a master. `CAI_Stalker::hunts`.
- **Alarm.** Who notices an enemy and begins to fight tells everybody of his faction within 30 metres, the men of other squads too. Whoever is killed before that betrays nobody. Everybody has to find the enemy with his own eyes: who does not see him knows only about where he is, from the last cry, and up to 80 metres there is nothing but the alarm. `CAI_Stalker::tell_comrades`, `CMemoryManager::update_known_places`.
- **Ambush.** When the enemy is lost, one of the squad stays behind his wall, silent, and fires when the other one comes near or shows his back. The more experienced he is, the longer he bears it, up to a minute. `CAI_Stalker::update_ambush`.
- **Nobody aims at bricks.** Behind a wall an enemy is expected where he would come into view: a man holds the door, the gap or the corner. `CAI_Stalker::expected_place`, used for every aim by `CSightManager::aim_over_ground`.
- **Torch.** In the dark a torch behind his back gives you away for certain. `CAI_Stalker::notice_torch`.
- **Reloading.** Who is seen while he reloads goes on out of sight and loads on the way.
- **Ranks.** Everybody has his own numbers between a novice and a master: accuracy, reaction, fear, grenades, treatment. `[ranks_properties]` in `gamedata/config/creatures/game_relations.ltx`.
- **Weapons.** Every class keeps its distance; launchers of all kinds work in the hands of people, and no round is lost any more, for the player too.
- **Broken numbers in the physics.** A body whose place or speed is not a number met every triangle of the level in each step, and the game went at one frame a second. Now it is put back and named in the log. `CPHElement::PhDataUpdate`, `dBodyStateFinite`.
- **The wounded** limp, crawl, fire from the ground, pretend to be helpless and strike from behind, treat themselves behind the first corner where nobody can hit them (`CAI_Stalker::update_healing`, `CStalkerPropertyEvaluatorShouldHeal`); comrades drag them out of the fire. Enemies may finish a man who lies, every faction in its own way: `[communities_finishing]`.
- **The last grenade.** Whoever cannot be saved may blow himself up with the enemies beside him: the wounded lies still and waits till somebody comes up to finish him, whoever passes by gets a bullet in the back. The Monolith does it for one enemy, others seldom, and on their feet only for several. `CAI_Stalker::should_sacrifice`, `[communities_sacrifice]` in `game_relations.ltx`.
- **Dashes.** Who has fired from one place long enough runs to another cover, sideways and firing from the hip. Big squads move several men at once.
- **Grenades** fly high or flat, over a wall, under a ceiling or to the corner behind which the enemy hides. The arm is drawn back once and the grenade leaves the hand: `CAI_Stalker::missile_delay`.
- **Stealth.** Light, dark and torches count, people steal up from one dark place to the next.
- **Things.** A barrel is kicked to the enemy and fired at when it has come to him, crates are kicked at him too, a man climbs on a crate from the dogs. `src/xrGame/ai/stalker/ai_stalker_things.cpp`.
- **Beasts.** A bloodsucker seizes the player and carries people off, a giant leaps, a chimera threatens, packs hunt together.
- **Smoke.** The smoke of shots and of grenades is a volume and hides people from each other; the fire of a blast is a volume too, it cools down and turns into smoke. The rain presses the smoke under the open sky down and washes it out, a grenade hides less in a storm. `src/xrEngine/Wind.cpp`, `gamedata/shaders/r5/smoke_view.cs`.
### Blood

All the numbers are in `[bloody_marks]` of `gamedata/config/system.ltx`; `blood_amount = 1` is the original game.

- **What comes off.** Every limb and the head bear so much damage of bullets, knives and teeth, and then come off along the shot: a shotgun near the head does it at once, a rifle needs a burst. A blast tears too, and throws blood to all sides of a room. The player and the people of the story stay whole. `CEntityAlive::AddLimbHit`, `UpdateTornLimbs`; `tear_shots`, `tear_hit`, `tear_bones`.
- **The stump** spurts for some seconds, weaker with every beat. `CEntityAlive::UpdateStumps`, `stump_time`.
- **The pieces** fly, roll, paint what they touch with less and less blood, and whoever walks into one kicks it away; a blast scatters those that lie around. They are no objects of the physics: one ray for a step. `src/xrGame/BodyPiece.cpp`.
- **Trails and pools.** A pool grows under the wound, and where the blood stands thick it mirrors what is around, by rays (`gamedata/shaders/r5/marks.ps`); a body that is kicked or dragged away leaves a trail and a new pool. `CEntityAlive::UpdateBloodPool`.
- **Beasts that eat.** Every beast tears lumps of meat off the dead, now and then an arm or a leg, and its muzzle is in blood, after a bite in a fight too. A dog that has eaten carries a limb away in its teeth, with blood on its way. `CEntityAlive::EatFrom`, `StainMuzzle`, `TakeLimb`.
- **Flies** gather over one who has been dead for a while. They leave when somebody comes near, in the rain, in a storm and at night. They are only heard so far, R5 does not draw the swarm yet; `flies_time = 0` switches them off. `CEntityAlive::UpdateFlies`, `flies_time`.
- **Jerks.** Some of the dead still jerk an arm or a leg for a few seconds, weaker and weaker. `twitch` in `entity_alive.cpp`.
- **To take it alone:** `BodyPiece.*`, the parts of `entity_alive.*` above, `[bloody_marks]`, `particles_blood.xr`, the models and textures `gore\*`. The code asks nothing of the rays; it has been tried on R5 only.

### Things and the physics

The library is the same ODE of the original game, with rolling friction taken over from its newer versions. `xrGame.dll` and `ode.dll` have to be built and copied together: they share the structure of a contact.

- **Things fall, fly and roll like things.** A crate, a barrel or a chair had twice the real gravity, lost two thirds of its speed in a second and could not turn faster than once and a half. Now it flies free, a barrel rolls to a stop, and how it bounces depends on both materials. The dead fall slower too. `src/xrGame/loose_things.cpp`, `[loose_things]` in `gamedata/config/system.ltx`.
- **Weights.** A chair weighed 60 kilograms. The weights of chairs, buckets, crates and barrels are in `[loose_things_mass]` by the model, add yours there.
- **Hands.** The key of use takes a crate, a barrel or a chair, up to 60 kilograms: the weapon goes away, the thing is carried before you. The fire throws it, the aim or the same key lets it go. A heavy one lags behind, is thrown not far and lets you neither run nor jump. What you have thrown hurts and stuns, by the same rule as a kick of a stalker. `CActorHands`, `loose_things::hit_power`; `hands_max_mass`, `hands_throw_energy` and the others may stand in the section of the actor.
- **Crates break.** The game could break them, but asked for so much energy that they never did. Now they break by the speed of a blow, whatever they weigh, slower blows add up; the planks lie for a minute and can be thrown. `break_speed`, `parts_time` in `[loose_things]`, `CPHCollisionDamageReceiver`.
- **Blasts** fling barrels and chairs twice as far as before, but none faster than `max_blast_speed`, and break the crates round them.
- **What flies hurts whoever it meets,** no matter who has sent it, and what comes down upon somebody hurts with its weight: a chair bruises, a crate from the second floor kills. `CThrownThings`.
- **Barrels go off one after another.** A blast lights the barrels beside it and sends them flying, and they go off in the air. `CExplosiveItem::fly`.
- **Water bears** what is lighter than it: crates, barrels, planks and the dead float, a safe sinks. The engine knew only that water slows down. `CPHElement::ApplyWater`, `body_buoyancy`.
- **Beasts and things.** A giant or a boar runs through crates and sends them at its enemy, a zombie strikes with its hand what it reaches, a zombied man kicks from afar: `CBaseMonster::push_things`, `[loose_things_push]`. Bored beasts play with light things, dogs most of all: the state was in the game with its timer, but nobody ever chose it. `CStateMonsterRestFun`, `[loose_things_play]`.
- **Loads on a rope.** A bullet, a knife or a blast tears the rope of a crane, and half a ton comes down upon whoever is under it. The cranes were in the game, but nothing brought them down. `hanging_things.cpp`, `[hanging_things]` says where a model is torn; `gamedata/scripts/hanging_loads.script` hangs four of them where people fight: in the hangar of the Garbage, over the ambush of the mercenaries on the Wild Territory, in the factory of the Yantar. Add your own places there. `bind_stalker.script` calls it once on a level.
- **Boarded doors.** About a hundred doors and windows of the Warehouses, the Radar and the Cordon are nailed up. A bloodsucker, a boar or a giant runs through the boards, a zombie strikes them down, a thrown crate breaks them. `CBaseMonster::find_board`.
- **Lamps.** A blast makes the light of the lamps swing and flicker, and the shadows with it. The shades are a part of the level and stay. `CHangingLamp::Sway`.
- **Every object may have its own gravity:** `EffectiveGravity` works for all its elements, `CPHElement::PhTune`.
- **Feet.** The ground under a foot was looked for only in the motions with marks of the steps; 45 of the 92 motions of the legs have none, all of the wounded among them. Now a foot stands there when it is low in the motion. `ik_anim_state::has_steps`.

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
- **Добежал и остался.** Новый враг или чужой взгляд не разворачивает на полпути. Осматриваются только стены, к которым подходит поза, а если враг за домом, боец держит улицу из-за угла. `CAI_Stalker::find_best_smart_cover`, `update_best_cover_actuality`, `loophole::can_watch`, `smart_cover::has_wall`.
- **По шагам:** в [STEPS.md](STEPS.md) написано, откуда какая фича, с файлами и ссылками на коммиты, чтобы забрать её в свой мод.
- **Отряды.** Клещи, перебежки под прикрытием, налёты, отход по очереди за дымом.
- **Никто не ждёт вечно.** Искать потерянного врага кто-то идёт всегда: сначала здоровые, потом снайперы и пулемётчики, потом хромые (`CAgentPlanManager::detour_mask`). Раненый, которого никто не видит, понемногу приходит в себя (`CAI_Stalker::update_wound_recovery`), а с пистолетом боец подходит ближе.
- **Охота.** Кто намного сильнее, сам идёт за тем, кто прячется, от укрытия к укрытию. Новичок от мастера убегает.
- **Тревога.** Кто заметил врага и вступил в бой, сообщает о нём всем своим в 30 метрах, и чужим отрядам тоже. Если убрать его раньше, остальные ничего не узнают. Найти врага каждый должен своими глазами: кто его не видит, знает только примерное место из последнего крика, а до 80 метров слышна одна тревога.
- **Засада.** Когда врага потеряли, один из отряда молча остаётся за стеной и стреляет, если тот подошёл близко или прошёл мимо и показал спину. Чем опытнее, тем дольше выжидает, до минуты.
- **В стену никто не целится.** Если враг за стеной, боец держит то место, откуда он выйдет: дверь, проём или угол. `CAI_Stalker::expected_place`, через него идут все прицеливания в `CSightManager::aim_over_ground`.
- **Фонарик.** В темноте свет фонарика из-за спины выдаёт наверняка.
- **Перезарядка.** Кого видно во время перезарядки, тот уходит с глаз и перезаряжается на ходу.
- **Ранги.** У каждого свои числа между новичком и мастером: меткость, реакция, страх, гранаты, лечение. Раздел `[ranks_properties]` в `game_relations.ltx`.
- **Оружие.** Каждый класс держит свою дистанцию. Все гранатомёты работают в руках у людей, заряд больше не теряется, у игрока тоже.
- **Сломанные числа в физике.** Вещь, у которой место или скорость «не число», каждый шаг сталкивалась со всем уровнем, и игра шла один кадр в секунду. Теперь она возвращается на место, а её имя пишется в журнал.
- **Раненые** хромают, ползут, отстреливаются лёжа, притворяются беспомощными и бьют в спину. Лечатся за первым же углом, где их никто не достанет (`CAI_Stalker::update_healing`), товарищи вытаскивают их из-под огня. Лежачего могут добить, у каждой группировки свой нрав.
- **Последняя граната.** Кого уже не спасти, тот может подорвать себя вместе с врагами. Раненый лежит тихо и ждёт, пока подойдут добивать, а кто прошёл мимо, получает пулю в спину. Монолиту хватит одного врага, остальные делают это редко, а стоя — только ради нескольких. `CAI_Stalker::should_sacrifice`, раздел `[communities_sacrifice]` в `game_relations.ltx`.
- **Рывки.** Отстрелялся с одного места — бежит боком в другое укрытие и стреляет от бедра. В большом отряде перебегают сразу несколько человек.
- **Гранаты** летят навесом или настильно, через стену, под потолком или к углу, за которым прячется враг. Замах один, граната вылетает из руки.
- **Скрытность.** Свет, темнота и фонарики имеют значение, подкрадываются от одного тёмного места к другому.
- **Вещи.** Бочку пинают к врагу и стреляют по ней, когда она докатилась. Ящиками тоже бьют, от собак залезают на ящик.
- **Звери.** Кровосос хватает игрока и утаскивает людей, псевдогигант прыгает, химера угрожает, стаи охотятся вместе.
- **Дым.** Дым выстрелов и гранат объёмный и скрывает людей друг от друга. Огонь взрыва тоже объёмный, он остывает и становится дымом. Дождь прижимает дым к земле и вымывает его: в ливень дымовая граната прячет хуже. `src/xrEngine/Wind.cpp`.
**Кровь**

Все числа в разделе `[bloody_marks]` файла `gamedata/config/system.ltx`; `blood_amount = 1` — как в оригинале.

- **Что отрывает.** Рука, нога и голова выдерживают определённый урон от пуль, ножей и зубов, а потом отлетают по ходу выстрела. Дробовик в упор сносит голову сразу, автомату нужна очередь. Взрыв тоже рвёт тело и раскидывает кровь по всей комнате. Игрок и сюжетные персонажи остаются целыми. `CEntityAlive::AddLimbHit`, `UpdateTornLimbs`; `tear_shots`, `tear_hit`, `tear_bones`.
- **Культя** несколько секунд бьёт кровью, с каждым толчком слабее. `CEntityAlive::UpdateStumps`, `stump_time`.
- **Оторванное** летит, катится и пачкает всё, чего коснётся, крови с каждым разом меньше. Кто на него набежит, тот его пнёт, а взрыв раскидает то, что лежит рядом. Физический движок в этом не участвует: один луч за шаг. `src/xrGame/BodyPiece.cpp`.
- **Следы и лужи.** Под раной растёт лужа, и где крови много, в ней лучами отражается всё вокруг (`gamedata/shaders/r5/marks.ps`). Если тело пнули или потащили, за ним тянется след, а на новом месте натекает новая. `CEntityAlive::UpdateBloodPool`.
- **Звери едят.** Любой зверь отрывает от трупа куски мяса, а иногда руку или ногу, и морда у него в крови, после укуса в бою тоже. Собака, поев, уносит добычу в зубах, за ней остаётся кровь. `CEntityAlive::EatFrom`, `StainMuzzle`, `TakeLimb`.
- **Мухи** слетаются на того, кто давно лежит мёртвым. Улетают, если кто-то подошёл, в дождь, в бурю и ночью. Пока их только слышно, R5 ещё не рисует рой; `flies_time = 0` выключает. `CEntityAlive::UpdateFlies`, `flies_time`.
- **Судороги.** У некоторых убитых ещё несколько секунд подёргиваются руки и ноги, всё слабее. `twitch` в `entity_alive.cpp`.
- **Чтобы забрать отдельно:** `BodyPiece.*`, перечисленные части `entity_alive.*`, `[bloody_marks]`, `particles_blood.xr`, модели и текстуры `gore\*`. От лучей код не зависит, но проверен только на R5.

**Вещи и физика**

Библиотека та же, ODE из оригинальной игры, из новых версий взято трение качения. `xrGame.dll` и `ode.dll` собирайте и копируйте вместе: у них общая структура контакта.

- **Вещи падают, летят и катятся как настоящие.** Тяжесть у ящика, бочки и стула была вдвое сильнее земной, за секунду терялось две трети скорости, а крутиться быстрее полутора оборотов в секунду они не могли. Теперь вещь летит свободно, бочка катится и останавливается, отскок зависит от обоих материалов. Убитые тоже падают плавнее. `src/xrGame/loose_things.cpp`, `[loose_things]` в `gamedata/config/system.ltx`.
- **Вес.** Стул весил 60 кг. Вес стульев, вёдер, ящиков и бочек задан по модели в `[loose_things_mass]`, свои вещи добавляйте туда же.
- **Руки.** Клавиша «использовать» берёт ящик, бочку или стул до 60 кг: оружие убирается, вещь несёшь перед собой. Огонь бросает, прицел или та же клавиша отпускает. Тяжёлая вещь отстаёт, летит недалеко и не даёт ни бежать, ни прыгать. Брошенное ранит и оглушает по тому же правилу, что и пинок сталкера. `CActorHands`, `loose_things::hit_power`; `hands_max_mass`, `hands_throw_energy` и другие числа можно задать в секции игрока.
- **Ящики ломаются.** Игра умела их ломать, но требовала такого сильного удара, что этого почти не случалось. Теперь важна скорость удара, а не вес, слабые удары копятся. Доски лежат минуту, их можно кидать. `break_speed`, `parts_time` в `[loose_things]`, `CPHCollisionDamageReceiver`.
- **Взрывы** раскидывают бочки и стулья вдвое дальше прежнего, но не быстрее `max_blast_speed`, а ящики вокруг разбивают.
- **Летящая вещь ранит любого на пути,** кто бы её ни пустил, а упавшая сверху бьёт весом: стул ушибёт, ящик со второго этажа убьёт. `CThrownThings`.
- **Бочки рвутся цепочкой.** Взрыв поджигает соседние бочки и раскидывает их, и они взрываются в воздухе. `CExplosiveItem::fly`.
- **Вода держит** то, что легче неё: ящики, бочки, доски и убитые плавают, сейф тонет. Раньше движок умел в воде только тормозить. `CPHElement::ApplyWater`, `body_buoyancy`.
- **Звери и вещи.** Гигант или кабан на бегу сносит ящики во врага, зомби бьёт рукой по всему, до чего дотянется, зомбированный пинает издалека: `CBaseMonster::push_things`, `[loose_things_push]`. От скуки звери играют с лёгкими вещами, чаще всех собаки: такое состояние с таймером в игре было, но его никто не включал. `CStateMonsterRestFun`, `[loose_things_play]`.
- **Груз на тросе.** Пуля, нож или взрыв рвёт трос крана, и полтонны падают на того, кто внизу. Краны в игре были, но уронить их было нечем. `hanging_things.cpp`, в `[hanging_things]` указано, где рвётся каждая модель; `gamedata/scripts/hanging_loads.script` развешивает четыре груза там, где дерутся: в ангаре на Свалке, над засадой наёмников на Дикой Территории и на заводе Янтаря. Свои места добавляйте туда же. Вызывает его `bind_stalker.script`, один раз на уровне.
- **Забитые двери.** На Армейских складах, Радаре и Кордоне досками забито около сотни дверей и окон. Кровосос, кабан и гигант проламывают их на бегу, зомби сбивает доски рукой, брошенный ящик тоже их ломает. `CBaseMonster::find_board`.
- **Лампы.** От взрыва свет ламп качается и мигает, и тени вместе с ним. Плафоны — часть уровня, они стоят на месте. `CHangingLamp::Sway`.
- **Своя тяжесть у каждого объекта:** `EffectiveGravity` действует на все его части, `CPHElement::PhTune`.
- **Ступни.** Землю под ногой искали только в движениях с метками шагов, а у 45 из 92 движений ног меток нет, в том числе у всех раненых. Теперь там ступня ставится на землю, когда она в движении внизу. `ik_anim_state::has_steps`.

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
