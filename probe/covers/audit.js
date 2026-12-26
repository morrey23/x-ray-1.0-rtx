// node audit.js log... : what of all that people can do has happened in ordinary fights, a column for each log. 0 in every one : the thing does not work or is too rare
const fs=require('fs'),p=require('path');const F=[
['Укрытия: поза за укрытием',/PROBE_POSE \d+ leaves/],['Укрытия: стрельба вслепую',/PROBE_BLIND \d/],['Укрытия: ложится',/PROBE_LIE \d+ lies/],['Рывок/перебежка в отряде',/runs forward/],['Отход по очереди',/runs back/],
['Обход сбоку',/goes round by/],['План: клещи',/-> pincer/],['План: налёт',/-> (raid|strike)/],['План: штурм',/-> attack/],['План: отход',/-> (fall back|break away)/],['Слияние отрядов',/PROBE_JOIN/],
['Двойки',/are a pair/],['Месть за напарника',/avenges/],['Жесты командира',/PROBE_SIGN/],['Крики',/PROBE_CRY/],['Подкрадывание',/PROBE_STEAL/],['Удар прикладом/ногой',/PROBE_MELEE \d+ begins/],
['Прыжок через преграду',/PROBE_JUMP \d+ rank \d+ jump/],['Кувырок',/PROBE_JUMP \d+ rank \d+ roll/],['Залезает от зверя',/goes to climb/],['Пинок вещи',/PROBE_THING \d+ kicks/],['Стреляет по бочке',/PROBE_THING \d+ rank \d+ fires at/],
['Граната',/PROBE_(THROW \d|THROWN \d+ rank)/],['Дым: просьба/бросок',/PROBE_THROW.*gd-05|smoke [1-9]/],['Гранатомёт',/PROBE_LAUNCHER \d+ has fired/],['Дробовик: атака',/PROBE_SHOTGUN \d+ rank \d+ attacks/],['Снайпер: смена места',/PROBE_SNIPER|PROBE_DISCOVERED/],
['Убегает от гранаты',/PROBE_ESCAPE \d+ rank \d+ runs/],['Падает от гранаты',/falls on his face/],['Прижат огнём',/PROBE_SUPPRESSED/],['Испуг',/PROBE_FRIGHT \d+ \(/],['Ослеп/оглушён',/PROBE_BLINDED/],['Избегает сильного',/PROBE_DANGER/],
['Хромает/ранен',/PROBE_WOUNDED .*-> (light|heavy)/],['Упал раненым',/PROBE_WOUNDED .*-> down/],['Ползёт',/turns on his belly/],['Отстреливается лёжа',/PROBE_LASTSTAND .* fires/],['Притворяется',/PROBE_FEIGN \d+ \(/],['Бьёт в спину',/strikes from behind/],
['Лечится сам',/PROBE_HEAL .* begins/],['Помощь: побежал',/PROBE_HELP .* goes? to/],['Помощь: поднял/аптечка',/PROBE_HELP .*(leaves a medkit|gets)/],['Тащит раненого',/PROBE_DRAG .* drags/],['Обыск тел',/PROBE_LOOT \d+ takes/],
['Смерть с анимацией',/PROBE_DEATH .* kill: wounded \d motion 1/],['Смерть без анимации',/PROBE_DEATH .* kill: wounded \d motion 0/],['Отрыв частей тела',/PROBE_LIMB|PROBE_PIECES/],['Пост покинут',/PROBE_POST/]];
const logs=process.argv.slice(2).map(f=>[p.basename(f,'.log').slice(0,8),fs.readFileSync(f,'latin1').split('\n')]);
console.log(''.padEnd(30)+logs.map(l=>l[0].padStart(8)).join('')+'   all');
for(const[name,r]of F){const c=logs.map(l=>l[1].filter(x=>r.test(x)).length),s=c.reduce((a,b)=>a+b,0);console.log((s?'  ':'! ')+name.padEnd(28)+c.map(x=>String(x).padStart(8)).join('')+String(s).padStart(6))}
