# r5-smart-cover

`main` with a new fight of people and beasts. Work in progress: it is played and measured, the balance is not finished, and the log is full of lines `PROBE_*`.

- **Covers that nobody has marked.** A stalker finds a wall, a crate or a barrel by rays and takes a pose behind it: looks out, fires blindly, reloads, throws a grenade. `src/xrGame/smart_cover.cpp`, `gamedata/config/misc/smart_covers.ltx`, `ai_use_smart_covers` in the console.
- **Step by step:** [STEPS.md](STEPS.md) says where every feature came from, with its files and links to the commits, to take one of them into your own mod.
- **Squads.** Pincers, runs under covering fire, raids, a retreat by turns behind smoke. `src/xrGame/agent_plan_manager.cpp`.
- **Ranks.** Everybody has his own numbers between a novice and a master: accuracy, reaction, fear, grenades, treatment. `[ranks_properties]` in `gamedata/config/creatures/game_relations.ltx`.
- **Weapons.** Every class keeps its distance; launchers of all kinds work in the hands of people, and no round is lost any more, for the player too.
- **The wounded** limp, crawl, fire from the ground, pretend to be helpless and strike from behind, treat themselves; comrades drag them out of the fire.
- **Dashes.** Who has fired from one place long enough runs to another cover, sideways and firing from the hip. Big squads move several men at once.
- **Grenades** fly high or flat, over a wall, under a ceiling or to the corner behind which the enemy hides.
- **Stealth.** Light, dark and torches count, people steal up from one dark place to the next.
- **Things.** Barrels are shot at, crates are kicked at the enemy, a man climbs on a crate from the dogs.
- **Beasts.** A bloodsucker seizes the player and carries people off, a giant leaps, a chimera threatens, packs hunt together.
- **Smoke and blood.** The smoke of shots and of grenades is a volume and hides people from each other; a blast tears a body.

## Animations

The library of the stalkers `gamedata/meshes/actors/stalker_animation.omf` is the one of Shadow of Chernobyl with motions of Call of Pripyat and with our own: the roll, the jump, the crawl, the fire from the ground, the treatment. The bloodsucker has the motions of the swamp one. The scripts that have made them are in `probe/anims`.

`probe/covers` holds the scenes and the measures: `arena.sh`, `military.sh`, `duels.sh`.

---

# r5-smart-cover (по-русски)

`main` и новый бой людей и зверей. Работа не закончена: в неё играют и её измеряют, баланс ещё не подогнан, в журнале много строк `PROBE_*`.

- **Укрытия без разметки.** Сталкер сам находит лучами стену, ящик или бочку и встаёт в позу: выглядывает, стреляет вслепую, перезаряжается, бросает гранату.
- **По шагам:** в [STEPS.md](STEPS.md) написано, откуда какая фича, с файлами и ссылками на коммиты, чтобы забрать её в свой мод.
- **Отряды.** Клещи, перебежки под прикрытием, налёты, отход по очереди за дымом.
- **Ранги.** У каждого свои числа между новичком и мастером: меткость, реакция, страх, гранаты, лечение. Раздел `[ranks_properties]` в `game_relations.ltx`.
- **Оружие.** Каждый класс держит свою дистанцию. Все гранатомёты работают в руках у людей, заряд больше не теряется, у игрока тоже.
- **Раненые** хромают, ползут, отстреливаются лёжа, притворяются беспомощными и бьют в спину, лечатся; товарищи вытаскивают их из-под огня.
- **Рывки.** Отстрелялся с одного места — бежит боком в другое укрытие и стреляет от бедра. В большом отряде перебегают сразу несколько человек.
- **Гранаты** летят навесом или настильно, через стену, под потолком или к углу, за которым прячется враг.
- **Скрытность.** Свет, темнота и фонарики имеют значение, подкрадываются от одного тёмного места к другому.
- **Вещи.** Стреляют по бочкам, пинают ящики во врага, от собак залезают на ящик.
- **Звери.** Кровосос хватает игрока и утаскивает людей, псевдогигант прыгает, химера угрожает, стаи охотятся вместе.
- **Дым и кровь.** Дым выстрелов и гранат объёмный и скрывает людей друг от друга, взрыв рвёт тело.

**Анимации.** Библиотека сталкеров `gamedata/meshes/actors/stalker_animation.omf` — это библиотека «Теней Чернобыля» с движениями из «Зова Припяти» и с нашими: кувырок, прыжок, ползание, стрельба лёжа, лечение. У кровососа движения болотного. Скрипты, которыми они собраны, лежат в `probe/anims`.
