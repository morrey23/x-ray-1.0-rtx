# r5-smart-cover

`main` with a new fight of people and beasts. Work in progress: it is played and measured, the balance is not finished. The lines `PROBE_*` that the scripts of `probe/covers` read are taken out by a commit of their own, revert it to measure.

- **Covers that nobody has marked.** A stalker finds a wall, a crate or a barrel by rays and takes a pose behind it: looks out, fires blindly, reloads, throws a grenade. `src/xrGame/smart_cover.cpp`, `gamedata/config/misc/smart_covers.ltx`, `ai_use_smart_covers` in the console.
- **Step by step:** [STEPS.md](STEPS.md) says where every feature came from, with its files and links to the commits, to take one of them into your own mod.
- **Squads.** Pincers, runs under covering fire, raids, a retreat by turns behind smoke. `src/xrGame/agent_plan_manager.cpp`.
- **Alarm.** Who notices an enemy and begins to fight tells everybody of his faction within 30 metres, the men of other squads too. Whoever is killed before that betrays nobody. Everybody has to find the enemy with his own eyes: who does not see him knows only about where he is, from the last cry, and up to 80 metres there is nothing but the alarm. `CAI_Stalker::tell_comrades`, `CMemoryManager::update_known_places`.
- **Ambush.** When the enemy is lost, one of the squad stays behind his wall, silent, and fires when the other one comes near or shows his back. The more experienced he is, the longer he bears it, up to a minute. `CAI_Stalker::update_ambush`.
- **Torch.** In the dark a torch behind his back gives you away for certain. `CAI_Stalker::notice_torch`.
- **Reloading.** Who is seen while he reloads goes on out of sight and loads on the way.
- **Ranks.** Everybody has his own numbers between a novice and a master: accuracy, reaction, fear, grenades, treatment. `[ranks_properties]` in `gamedata/config/creatures/game_relations.ltx`.
- **Weapons.** Every class keeps its distance; launchers of all kinds work in the hands of people, and no round is lost any more, for the player too.
- **The wounded** limp, crawl, fire from the ground, pretend to be helpless and strike from behind, treat themselves; comrades drag them out of the fire. Enemies may finish a man who lies, every faction in its own way: `[communities_finishing]`.
- **Dashes.** Who has fired from one place long enough runs to another cover, sideways and firing from the hip. Big squads move several men at once.
- **Grenades** fly high or flat, over a wall, under a ceiling or to the corner behind which the enemy hides. The arm is drawn back once and the grenade leaves the hand: `CAI_Stalker::missile_delay`.
- **Stealth.** Light, dark and torches count, people steal up from one dark place to the next.
- **Things.** A barrel is kicked to the enemy and fired at when it has come to him, crates are kicked at him too, a man climbs on a crate from the dogs. `src/xrGame/ai/stalker/ai_stalker_things.cpp`.
- **Beasts.** A bloodsucker seizes the player and carries people off, a giant leaps, a chimera threatens, packs hunt together.
- **Smoke and blood.** The smoke of shots and of grenades is a volume and hides people from each other; the fire of a blast is a volume too, it cools down and turns into smoke; a blast tears a body. `src/xrEngine/Wind.cpp`, `gamedata/shaders/r5/smoke_view.cs`.

## Animations

The library of the stalkers `gamedata/meshes/actors/stalker_animation.omf` is the one of Shadow of Chernobyl with motions of Call of Pripyat and with our own: the roll, the jump, the crawl, the fire from the ground, the treatment. The bloodsucker has the motions of the swamp one. The scripts that have made them are in `probe/anims`.

`probe/covers` holds the scenes and the measures: `arena.sh`, `military.sh`, `duels.sh`.

---

# r5-smart-cover (по-русски)

`main` и новый бой людей и зверей. Работа не закончена: в неё играют и её измеряют, баланс ещё не подогнан. Строки `PROBE_*`, которые читают скрипты из `probe/covers`, убраны отдельным коммитом: чтобы мерить, его нужно откатить.

- **Укрытия без разметки.** Сталкер сам находит лучами стену, ящик или бочку и встаёт в позу: выглядывает, стреляет вслепую, перезаряжается, бросает гранату.
- **По шагам:** в [STEPS.md](STEPS.md) написано, откуда какая фича, с файлами и ссылками на коммиты, чтобы забрать её в свой мод.
- **Отряды.** Клещи, перебежки под прикрытием, налёты, отход по очереди за дымом.
- **Тревога.** Кто заметил врага и вступил в бой, сообщает о нём всем своим в 30 метрах, и чужим отрядам тоже. Если убрать его раньше, остальные ничего не узнают. Найти врага каждый должен своими глазами: кто его не видит, знает только примерное место из последнего крика, а до 80 метров слышна одна тревога.
- **Засада.** Когда врага потеряли, один из отряда молча остаётся за стеной и стреляет, если тот подошёл близко или прошёл мимо и показал спину. Чем опытнее, тем дольше выжидает, до минуты.
- **Фонарик.** В темноте свет фонарика из-за спины выдаёт наверняка.
- **Перезарядка.** Кого видно во время перезарядки, тот уходит с глаз и перезаряжается на ходу.
- **Ранги.** У каждого свои числа между новичком и мастером: меткость, реакция, страх, гранаты, лечение. Раздел `[ranks_properties]` в `game_relations.ltx`.
- **Оружие.** Каждый класс держит свою дистанцию. Все гранатомёты работают в руках у людей, заряд больше не теряется, у игрока тоже.
- **Раненые** хромают, ползут, отстреливаются лёжа, притворяются беспомощными и бьют в спину, лечатся; товарищи вытаскивают их из-под огня. Лежачего могут добить, у каждой группировки свой нрав.
- **Рывки.** Отстрелялся с одного места — бежит боком в другое укрытие и стреляет от бедра. В большом отряде перебегают сразу несколько человек.
- **Гранаты** летят навесом или настильно, через стену, под потолком или к углу, за которым прячется враг. Замах один, граната вылетает из руки.
- **Скрытность.** Свет, темнота и фонарики имеют значение, подкрадываются от одного тёмного места к другому.
- **Вещи.** Бочку пинают к врагу и стреляют по ней, когда она докатилась. Ящиками тоже бьют, от собак залезают на ящик.
- **Звери.** Кровосос хватает игрока и утаскивает людей, псевдогигант прыгает, химера угрожает, стаи охотятся вместе.
- **Дым и кровь.** Дым выстрелов и гранат объёмный и скрывает людей друг от друга. Огонь взрыва тоже объёмный, он остывает и становится дымом. Взрыв рвёт тело.

**Анимации.** Библиотека сталкеров `gamedata/meshes/actors/stalker_animation.omf` — это библиотека «Теней Чернобыля» с движениями из «Зова Припяти» и с нашими: кувырок, прыжок, ползание, стрельба лёжа, лечение. У кровососа движения болотного. Скрипты, которыми они собраны, лежат в `probe/anims`.
