# Pong – teljes projektdokumentáció

Kétszemélyes Pong játék STM32 Nucleo-F446ZE lapkán, egy OLED kijelzőhöz hozzákötve. A kijelzőt a Lab04-ben alkalmazott `OLED_*` könyvtár kezeli. Az ütőket két potméter, a labdát TIM2 megszakítás mozgatja, a gólt két LED jelzi.

![](Pong.png)

## 1. Funkciók

- Grafikus pálya: pontszám-sáv, szaggatott középvonal, két ütő, labda, állapotfüggő feliratok.
- Két ütő analóg potméterrel.
- Időzített labdamozgás: TIM2 megszakítás, 100 Hz.
- Külső START gomb: indítás, szünet, új játék.
- Két külső LED gólvisszajelzésre (zöld: P1, piros: P2).
- Meccs: az első, 5 pontot elérő játékos nyer.

## 2. Hardver

| Alkatrész | Részletek |
|---|---|
| Mikrokontroller | STM32 Nucleo-F446ZE |
| Kijelző | OLED kijelző |
| Ütőirányítás | 2 db potméter  |
| Gomb | 1 db nyomógomb, mely nem a lapon található |
| Visszajelzés | 2 db LED (zöld, piros), mindkettő 330 Ω-os soros ellenállással |

## 3. Bekötés

| Funkció | Láb (Nucleo) |
|---|---
| OLED SDA | PF0 
| OLED SCL | PF1 
| P1 ütő (bal) potméter | PA3 (A0) 
| P2 ütő (jobb) potméter | PC0 (A1) 
| START gomb | PF12 (D8) 
| P1 gól LED (zöld) | PD14 (D10) 
| P2 gól LED (piros) | PD15 (D9) 
| Tápfeszültség | 3.3 V, GND 

**LED-ek polaritása:** a hosszabb láb (anód) megy a PD14/PD15 kivezetésre, a rövidebb láb (katód) megy a 330 Ω-os ellenálláson keresztül a GND-re.

**Gomb:** az egyik lába 3.3 V-ra, a másik lába PF12-re. A belső pull-down miatt lenyomva a láb 1 lesz, a megszakítás ekkor fut le.

## 4. Fájlok

| Fájl | Szerep | Forrás |
|---|---|---|
| `Core/Inc/OLED.h`, `Core/Src/OLED.c` | kijelzőt kezelő fájlok | Lab04 |
| `Core/Inc/OLED_conf.h`, `OLED_fonts.h`, `Core/Src/OLED_fonts.c` | I2C beállítás, betűtípusok | Lab04 |
| `Core/Inc/pong.h` | Konstansok, lábkiosztás, prototípusok | Saját |
| `Core/Src/pong.c` | Játéklogika, állapotgép, fizika, kirajzolás | Saját |
| `Core/Src/main.c` | Inicializálás, ADC, timer, megszakítások | Saját (CubeMX-vázon) |

## 5. Programszerkezet

**Két ütem:**
1. **Főciklus (`while(1)`):** a két potmétert beolvassa, egyszerű aluláteresztő szűréssel simítja (`x += (új − x)/4`), átadja a játéknak (`Pong_SetPaddleInputs`), majd kirajzolja a képet (`Pong_Render`).
2. **TIM2 megszakítás (100 Hz):** `Pong_Tick()`, itt fut a játéklogika.

**Adatfolyam egy képkockán:**
ADC → szűrés → `Pong_SetPaddleInputs` → `Pong_Tick` (fizika és állapotgép, megszakításban) → `Pong_Render` (pillanatkép kritikus szakaszban, rajz a képpufferbe) → `OLED_UpdateScreen` (I2C).

**Megosztott változók:** az `in_p1`, `in_p2` és `btn_flag` `volatile`, mert a megszakítás és a főciklus is használja.

## 7. Játékmenet (állapotgép)

| Állapot | Mikor lép be | Történik | Kilép ha |
|---|---|---|---|
| READY | Indulás, új meccs | „PONG” felirat, 3 s visszaszámlálás | gomb vagy lejár az idő → PLAY |
| PLAY | Játék közben | labda mozog, ütközések, gólok | gomb → PAUSE; gól → GOAL vagy OVER |
| PAUSE | Gomb PLAY közben | „SZUNET” felirat, a labda áll | gomb → PLAY |
| GOAL | Gól, nincs győztes | „GOL! P1/P2” felirat, a gólt szerző LED-je 1 s-ig világít | 1 s után → PLAY, a labda a gólt kapó játékos felé indul |
| OVER | Valaki eléri az 5 pontot | „P1/P2 NYERT!”, a győztes LED-je 2 Hz-cel villog | gomb vagy 10 s → új meccs (READY) |

## 7. Fizika

- **Labda:** 2×2 px. Pozíciója `bx`, `by`, sebessége `vx`, `vy` (px/tick).
- **Kezdés:** sebesség 0.6 px/tick, kezdőmagasság a pálya közepe körül ±15 px.
- **Ütők:** 2×14 px. Az ütközés a labda és az ütő átfedésekor történik.
- **Visszapattanás:** a kipattanási szög a találkozási ponttól függ, az ütő közepén egyenes, a szélén legfeljebb 60°.
- **Gyorsulás:** minden ütés után a sebesség ×1.04, legfeljebb 1.6 px/tick.
- **Gól:** ha a labda teljesen kimegy (`bx < −2` vagy `bx > 128`).
- **Kezdés:** Véletlen szám által döntődik el.


## 8. Állítható paraméterek

**`pong.h`:**
- `PONG_TICK_HZ` (100): a labdamozgás frekvenciája. Ha változtatod, a TIM2 beállítást is igazítani kell, és a sebességértékeket is át kell számolni.
- `PONG_WIN_SCORE` (5): ennyi pontig tart a meccs.
- `POT_P1_INVERT`, `POT_P2_INVERT` (0): 1-re állítva az adott ütő fordítva követi a potmétert.

**`pong.c` (fájl eleje):**
- `BALL_SPEED_START`: kezdősebesség, px/tick. Csökkentése lassít.
- `BALL_SPEED_MAX`: sebesség plafonja. 2 px fölé ne állítsd, mert a labda átugorhat az ütőn.
- `BALL_SPEEDUP`: gyorsulás minden ütés után.
- `MAX_BOUNCE_ANGLE`: az ütő szélén kipattanó labda maximális szöge.
- `READY_TICKS`, `GOAL_TICKS`, `OVER_TICKS`: a visszaszámlálás, gólkésleltetés és meccsvég hossza.

## 9. Build és feltöltés

1. Nyisd meg a projektet STM32CubeIDE-ben, vagy generáld újra a CubeMX-ből a beállításokkal.
2. Másold be a `pong.c`, `pong.h`, `main.c` (USER CODE részek) és az OLED fájlokat.
3. Build (Ctrl+B), majd Debug/Run a Nucleo-n.

