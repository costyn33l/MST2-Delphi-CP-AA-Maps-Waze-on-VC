# MST2 Delphi: hărțile din CarPlay / Android Auto în Virtual Cockpit-ul de 12,3"

[English](README.md) | **Română**

Arată harta de navigație a telefonului (Waze, Apple Maps, Google Maps) în ceasurile digitale VW de 12,3", în locul hărții de fabrică, pe o unitate Delphi MST2 (MIB2 Standard). Merge cu CarPlay și Android Auto. Totul se instalează de pe un singur card SD, cu backup, setări în meniul verde și restaurare completă.

![Mărimi și teme](docs/images/size-and-theme.png)

*Hartă de test desenată, trecută prin codul real de imagine. Nu este o poză dintr-o mașină.*

> [!WARNING]
> **Versiune beta, făcută pentru un singur firmware și testată într-o singură mașină.** Înlocuiește programe de pe unitate. Dacă nu știi cum ai recupera unitatea, nu instala. Fără garanție, totul pe răspunderea ta. Fără legătură cu VW, Aptiv/Delphi, Apple, Google sau Waze.

## Compatibilitate

| | Suportat |
|---|---|
| Unitate | Delphi MST2 cu navigație de fabrică (**STD2Nav**), MU **0879**, software **MST2_EU_VW_P0879D**, varianta 17268 |
| Ceasuri | AID de 12,3", testat cu **3G0920791C**, HW 407, SW 3195 |
| Încercat în mașină | CarPlay cu Waze și Apple Maps (iPhone 13 Pro, iPhone 18 Pro), Android Auto. Google Maps în CarPlay ar trebui să meargă la fel, dar nu a fost încercat. |

Programul de instalare compară fișierele de fabrică după SHA-256 și **refuză orice altă versiune, fără să modifice nimic**. Alte unități (fără navigație, alt număr MU, ceasuri de 10,25") nu sunt suportate; vezi [tetesh/mst2-delphi-mod](https://github.com/tetesh/mst2-delphi-mod).

## Ce îți trebuie

1. **O unitate care pornește `delphi.sh` de pe cardul SD.** Asta face activatorul MST2 de la Congo + Duke. Este un proiect separat și nu este inclus aici.
2. **Harta de fabrică vizibilă în ceasuri.** Harta telefonului ia locul imaginii hărții de fabrică, deci aceasta trebuie să meargă întâi (cardul cu hărți în SD2).
3. **`navignore_vw.jar`** (NavIgnore). Ține pornită navigația de fabrică în timp ce navighează telefonul. Conține clase modificate din softul de fabrică, de aceea nu este publicat aici. Îl găsești în pachetul SD pentru Delphi de la [lprot](https://www.drive2.ru/b/647754736589611644/), ca `patch/java/navignore_vw.jar`:
   - 23.733 octeți
   - SHA-256 `115ed7618194157955e9bbd6061c2629951ae30c910a5636e4c3562d948c5984`
   - Nu este nevoie de el dacă acest NavIgnore este deja instalat pe unitate.
4. Un card SD, FAT32, neprotejat la scriere, cu cel puțin 100 MB liberi.

## Instalare

1. Parchează mașina. Motorul pornit sau un încărcător la baterie, **telefonul deconectat**.
2. Descarcă **[aanav-0.12-sdcard.zip](https://github.com/costyn33l/MST2-Delphi-CP-AA-Maps-Waze-on-VC/raw/main/download/aanav-0.12-sdcard.zip)** și dezarhivează-l pe rădăcina cardului. (Folderul [`sdcard`](sdcard) din acest repo are aceleași fișiere.) Cardul arată apoi așa:

   ```
   delphi.sh
   ACTION.txt
   README.txt
   CITESTE.txt
   aanav/
   ```
3. Copiază `navignore_vw.jar` în folderul `aanav` de pe card.
4. Pune cardul în **SD1** și pornește unitatea. Așteaptă **3 minute**. Ecranul verde înseamnă că scriptul s-a terminat fără eroare, cel roșu înseamnă eroare. Ecranul rămâne până la următoarea repornire.
5. Scoate cardul și deschide `RESULT.txt`. Trebuie să scrie **`INSTALLATION SUCCESSFUL`**. Dacă scrie `REFUSED` sau `NOT INSTALLED`, nimic nu este activ, iar linia de deasupra spune de ce.
6. **Copiază folderul `BACKUP` de pe card pe calculator și păstrează-l.** Sunt fișierele originale ale unității tale.
7. Oprește contactul, încuie mașina și așteaptă **5 minute**, ca unitatea și ceasurile să se închidă complet.
8. Pornește mașina și lasă unitatea pornită cel puțin 2 minute. Așa se confirmă pornirea (vezi *Protecție* mai jos).

**Actualizare:** șterge de pe card `delphi.sh`, `ACTION.txt` și folderul `aanav`, copiază fișierele noi și repetă pașii. Setările se păstrează. `navignore_vw.jar` nu mai este necesar.

## Folosire

1. Deschide harta de fabrică în ceasuri.
2. Conectează telefonul prin cablu, deschide CarPlay sau Android Auto și pornește o rută în Waze, Apple Maps sau Google Maps.
3. După câteva secunde harta telefonului ia locul celei de fabrică. Când deconectezi telefonul, revine harta de fabrică.

Fă toate setările cu mașina parcată.

## Meniu

Ține apăsat **MENU** aproximativ 10 secunde > Green Engineering Menu > **aanav**. Dacă meniul verde nu se deschide, trebuie activat Developer mode în modulul 5F (VCDS, OBDeleven etc.).

| Ecran | Ce face |
|---|---|
| `aanav` | Stare (Status), verificare completă, Mod ON / OFF, salvarea jurnalului pe card |
| `aanav-carplay` | Hartă cu sau fără indicații, poziția indicațiilor, limita de viteză |
| `aanav-size-theme` | **Mărimea CarPlay: 139 până la 320 dpi**; tema: mereu noapte sau cum alege aplicația |
| `aanav-androidauto` | Cardul de viraj, mărimea |
| `aanav-picture` | Margini, limita de trafic video către ceasuri |
| `aanav-navignore` | NavIgnore ON / OFF |
| `aanav-restore` | Pasul 1 verifică originalele, pasul 2 pune totul la loc |

- **Un dpi mai mic înseamnă semne mai mici și mai multă hartă.** O mărime sau o temă nouă se aplică la următoarea conectare a telefonului.
- 139 dpi este cam aceeași mărime ca pe Android Auto, dar cere cel mai mult de la procesor. Dacă harta sacadează, alege 200 dpi sau mai mult. Dacă unitatea nu ține pasul, trece singură cu o treaptă mai jos la următoarea conectare.
- **Mereu noapte:** telefonului i se spune că ceasurile sunt în mod noapte. Dacă aplicația (Waze) trimite totuși harta de zi, unitatea îi schimbă culorile. Traseul păstrează culoarea din aplicație.

## Restaurare

În ambele variante totul este pus la loc și verificat prin SHA-256, iar NavIgnore este și el scos:

- **Din meniul verde:** `aanav-restore` > pasul 1 > pasul 2, apoi repornește. Merge și fără card.
- **De pe card:** scrie `RESTORE` în `ACTION.txt`, pornește unitatea cu cardul, așteaptă 3 minute, verifică `RESTORE SUCCESSFUL` în `RESULT.txt`, repornește.

Dacă NavIgnore era deja pe unitate și nu mai există nicăieri `runHMI.sh` original, NavIgnore rămâne; programul spune asta.

**Restaurează mereu înainte de o actualizare de soft a unității.**

## Protecție

- Niciun fișier de fabrică nu este înlocuit înainte să existe o copie verificată pe unitate **și** pe card.
- După trei porniri la rând mai scurte de 2 minute, modul se oprește singur la a patra, împreună cu NavIgnore. Nu face deci trei porniri scurte la rând. Îl pornești din nou cu *Mod ON*.
- Un fișier gol numit `aanav-off` pe cardul SD oprește și el modul.
- Dacă decodorul dă eroare, revine harta de fabrică și decodorul pornește din nou. Unitatea nu se repornește.

## Probleme

| Ce vezi | Ce faci |
|---|---|
| `REFUSED: ... differs from P0879D` | Alt firmware sau un fișier schimbat de alt mod. Nu este suportat. |
| `REFUSED: navignore_vw.jar is missing` | Copiază-l în folderul `aanav` de pe card. |
| `REFUSED: another cluster map mod is installed` | Dezinstalează-l întâi pe acela. |
| Harta de fabrică nu apare în ceasuri | `aanav-navignore` > OFF, repornește. Dacă nu ajută: restaurare. |
| Harta telefonului nu apare | Harta de fabrică trebuie să fie deschisă în ceasuri. Vezi `aanav` > Status. |
| Harta sacadează | `aanav-size-theme` > 200 dpi sau mai mult, reconectează telefonul. Apoi `aanav-picture` > 3500 kbit/s. |
| Mărimea sau tema nu se schimbă | Deconectează telefonul și conectează-l din nou. `aanav` > Status arată mărimea cerută și cea primită. |
| Ecranul verde rămâne cu cardul în unitate | Repornește fără card. Cardul este necesar doar pentru instalare și jurnale. |

**Raportarea unei probleme:** lasă cardul în SD1 și testează câteva minute. Apoi deschide un issue cu `RESULT.txt`, folderele `LOG` și `DIAG` și o poză. **Nu urca niciodată `BACKUP` sau `CRASHES`**: conțin programe de fabrică, iar rapoartele de cădere pot conține date personale.

## Restul

Comenzile din `ACTION.txt`, ce se modifică pe unitate, mulțumirile și explicațiile tehnice sunt în [versiunea engleză](README.md#commands-in-actiontxt).

**Licență:** doar uz necomercial, vezi [LICENSE.md](LICENSE.md). Nu vinde modul și nici instalarea lui.
