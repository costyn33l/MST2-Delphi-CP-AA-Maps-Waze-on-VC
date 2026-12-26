# MST2 Delphi: hărțile din CarPlay / Android Auto în Virtual Cockpit-ul de 12,3"

[English](README.md) | **Română**

Arată harta de navigație a telefonului (Waze, Apple Maps, Google Maps) în ceasurile digitale VW de 12,3", în locul hărții de fabrică, pe o unitate Delphi MST2 (MIB2 Standard). Merge cu CarPlay și Android Auto. Totul se instalează de pe un singur card SD, cu backup, setări în meniul verde și restaurare completă.

![Google Maps din CarPlay în ceasuri, cu ruta](docs/images/car-google-maps.jpg)

*Google Maps din CarPlay în ceasuri și pe unitate, MST2_EU_VW_P0879D.*

![Google Maps din CarPlay în mers](docs/images/car-google-maps.gif)

*În mers. [Filmarea](docs/video/car-google-maps.mp4) (fără sunet).*

> [!WARNING]
> **Versiune beta, testată într-o singură mașină, cu un singur firmware.** Alte versiuni sunt recunoscute, dar nimeni nu a mers încă cu ele. Înlocuiește programe de pe unitate. Dacă nu știi cum ai recupera unitatea, nu instala. Fără garanție, totul pe răspunderea ta. Fără legătură cu VW, Aptiv/Delphi, Apple, Google sau Waze.

## Compatibilitate

| | Suportat |
|---|---|
| Unitate | Delphi MST2 cu navigație de fabrică (**STD2Nav**), vezi versiunile de mai jos |
| Ceasuri | AID de 12,3", testat cu **3G0920791C**, HW 407, SW 3195 |
| Încercat în mașină | CarPlay cu Waze, Apple Maps și Google Maps (iPhone 13 Pro, iPhone 18 Pro), Android Auto |

| Software (STD2Nav) | Stadiu |
|---|---|
| **MST2_EU_VW_P0879D**, MU 0879 | Folosit în mașină cu 0.11. 0.17 este testat în simulator și încă neconfirmat în mașină |
| **MST2_EU_VW_P0867D**, MU 0867 | Comparat fișier cu fișier cu firmware-ul și testat în simulator, **încă neîncercat în mașină** |
| **MST2_EU_VW_P0883D**, MU 0883 | Comparat și simulat la fel ca P0867D, **încă neîncercat în mașină**. Folosește biblioteca Android Auto făcută de tetesh pentru MU 0883, trecută și la ei ca netestată încă în mașină |
| **MST2_EU_VW_P0891D**, MU 0891 | Comparat și simulat la fel ca P0867D, **încă neîncercat în mașină**. Aceleași biblioteci CarPlay și Android Auto ca la P0879D |
| Alte versiuni STD2Nav | Recunoscute de programul de instalare dacă se potrivesc, vezi mai jos. Neîncercate. |

**Programul de instalare află singur pe ce rulează.** Nu instalează niciodată pe ceva ce nu înțelege:

1. O versiune din tabel este recunoscută după SHA-256 al programelor ei.
2. La orice altă versiune compară programele cu lista de sume de control pe care fiecare firmware o lasă pe unitate (`hashes.txt`), caută după cod funcția de imagine din NavigationServer și verifică bibliotecile CarPlay. Dacă totul se potrivește, spune asta, dar instalează doar dacă scrii **`INSTALL AUTO`** în `ACTION.txt`.
3. Dacă una dintre aceste părți lipsește sau este alta, spune `REFUSED` și **nu modifică nimic**. Dacă doar biblioteca Android Auto sau versiunea HMI este necunoscută, lasă deoparte numai partea aceea (harta din Android Auto, respectiv NavIgnore).

**Ca să verifici o unitate fără să modifici nimic**, scrie `DETECT` în `ACTION.txt`. Răspunsul este în `RESULT.txt`, iar `UNIT.txt` descrie unitatea (doar nume, mărimi și sume de control). Pentru o versiune refuzată, deschide un issue cu `UNIT.txt`.

![Ceasurile cu harta telefonului și versiunea de soft a unității](docs/images/car-version.jpg)

*Mașina pe care a fost făcut: MST2_EU_VW_P0879D, MU 0879, unitatea 3Q0035874C. Pe unitate: Actualizare softw. > Versiuni.*

Nu sunt suportate unitățile fără navigație de fabrică (STD2, STD2Plus), pentru că harta telefonului ia locul imaginii hărții de fabrică. Pentru STD2Plus vezi [tetesh/mst2-delphi-mod](https://github.com/tetesh/mst2-delphi-mod). Ceasurile de 10,25" nu au fost încercate.

## Ce îți trebuie

1. **O unitate care pornește `delphi.sh` de pe cardul SD.** Asta face activatorul MST2 de la Congo + Duke. Este un proiect separat și nu este inclus aici.
2. **Harta de fabrică vizibilă în ceasuri.** Harta telefonului ia locul imaginii hărții de fabrică, deci aceasta trebuie să meargă întâi (cardul cu hărți în SD2).
3. Un card SD, FAT32, neprotejat la scriere, cu cel puțin 100 MB liberi.

**NavIgnore este inclus** (`aanav/navignore_vw.jar`, din pachetul SD pentru Delphi de la [lprot](https://www.drive2.ru/b/647754736589611644/)) și se instalează împreună cu harta. Ține pornită navigația de fabrică în timp ce navighează telefonul.

> [!IMPORTANT]
> `navignore_vw.jar` este format din clase modificate ale softului de fabrică. Este aici doar pentru că repo-ul este privat: nu îl da mai departe public și citește [THIRD_PARTY_NOTICES.md](THIRD_PARTY_NOTICES.md) înainte să faci repo-ul public.

## Instalare

1. Parchează mașina. Motorul pornit sau un încărcător la baterie, **telefonul deconectat**.
2. Descarcă **[aanav-0.17-sdcard.zip](https://github.com/costyn33l/MST2-Delphi-CP-AA-Maps-Waze-on-VC/raw/main/download/aanav-0.17-sdcard.zip)** și dezarhivează-l pe rădăcina cardului. (Folderul [`sdcard`](sdcard) din acest repo are aceleași fișiere.) Cardul arată apoi așa:

   ```
   delphi.sh
   ACTION.txt
   README.txt
   CITESTE.txt
   aanav/
   ```
3. Pune cardul în **SD1** și pornește unitatea. Așteaptă **3 minute**. Ecranul verde înseamnă că scriptul s-a terminat fără eroare, cel roșu înseamnă eroare. Ecranul rămâne până la următoarea repornire.
4. Scoate cardul și deschide `RESULT.txt`. Trebuie să scrie **`INSTALLATION SUCCESSFUL`**. Dacă scrie `REFUSED` sau `NOT INSTALLED`, nimic nu este activ, iar linia de deasupra spune de ce.
5. **Copiază folderul `BACKUP` de pe card pe calculator și păstrează-l.** Sunt fișierele originale ale unității tale.
6. Oprește contactul, încuie mașina și așteaptă **5 minute**, ca unitatea și ceasurile să se închidă complet.
7. Pornește mașina și lasă unitatea pornită cel puțin 2 minute. Așa se confirmă pornirea (vezi *Protecție* mai jos).

**Actualizare:** șterge de pe card `delphi.sh`, `ACTION.txt` și folderul `aanav`, copiază fișierele noi și repetă pașii. Setările se păstrează.

## Folosire

1. Deschide harta de fabrică în ceasuri.
2. Conectează telefonul prin cablu, deschide CarPlay sau Android Auto și pornește o rută în Waze, Apple Maps sau Google Maps.
3. După câteva secunde harta telefonului ia locul celei de fabrică. Când deconectezi telefonul, revine harta de fabrică.

Fă toate setările cu mașina parcată.

## Meniu

Ține apăsat **MENU** aproximativ 10 secunde > Green Engineering Menu > **aanav**. Dacă meniul verde nu se deschide, trebuie activat Developer mode în modulul 5F (VCDS, OBDeleven etc.).

| Ecran | Ce face |
|---|---|
| `aanav` | Stare (Status), unitatea și versiunea de soft, verificare completă, Mod ON / OFF, salvarea jurnalului pe card |
| `aanav-carplay` | Hartă cu sau fără indicații, poziția indicațiilor, limita de viteză |
| `aanav-size-theme` | **Mărimea CarPlay: 139 până la 320 dpi**; tema: mereu noapte sau cum alege aplicația |
| `aanav-androidauto` | Cardul de viraj, mărimea |
| `aanav-picture` | Margini, limita de trafic video către ceasuri |
| `aanav-navignore` | NavIgnore ON / OFF |
| `aanav-restore` | Pasul 1 verifică originalele, pasul 2 pune totul la loc |

![Mărimi și teme](docs/images/size-and-theme.png)

*Mărimile și temele comparate: o hartă de test desenată, trecută prin codul real de imagine.*

<img src="docs/images/menu-0.10.jpg" width="420" alt="Ecranul aanav-size-theme din meniul verde">

*Ecranul `aanav-size-theme` în mașină, fotografiat cu versiunea 0.10. Din 0.12 meniul este în engleză, iar din 0.11 sunt mai multe mărimi.*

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
- Un fișier gol numit `aanav-off` pe cardul SD oprește și el modul. Cardul trebuie să fie introdus când pornește unitatea.
- Dacă decodorul dă eroare, revine harta de fabrică și decodorul pornește din nou. Unitatea nu se repornește.

## Probleme

| Ce vezi | Ce faci |
|---|---|
| `REFUSED: ... is not the factory file` | Fișierul a fost schimbat de alt mod. Restaurează-l întâi pe acela. |
| `REFUSED: ... is another version than the one this mod knows`, `the picture function was found 0 times` | Firmware-ul nu se potrivește. Deschide un issue cu `UNIT.txt`. |
| `REFUSED: this version was recognised by itself` | Pare să se potrivească, dar nu a încercat-o nimeni. `INSTALL AUTO` instalează totuși, pe răspunderea ta. |
| `REFUSED: navignore_vw.jar is missing` | Folderul `aanav` nu a fost copiat complet. Dezarhivează din nou arhiva. |
| `REFUSED: another cluster map mod is installed` | Dezinstalează-l întâi pe acela. |
| Harta de fabrică nu apare în ceasuri | `aanav-navignore` > OFF, repornește. Dacă nu ajută: restaurare. |
| Harta telefonului nu apare | Harta de fabrică trebuie să fie deschisă în ceasuri. Vezi `aanav` > Status. |
| Harta sacadează | `aanav-size-theme` > 200 dpi sau mai mult, reconectează telefonul. Apoi `aanav-picture` > 3500 kbit/s. |
| Mărimea sau tema nu se schimbă | Deconectează telefonul și conectează-l din nou. `aanav` > Status arată mărimea cerută și cea primită. |
| Ecranul verde rămâne cu cardul în unitate | Repornește fără card. Cardul este necesar doar pentru instalare și jurnale. |

**Harta a dispărut în timpul mersului:** unitatea notează ce s-a întâmplat și păstrează notițele și după oprirea contactului. Introdu un card și alege în meniul `aanav` salvarea jurnalului pe card; răspunsul este în `LOG/start-…/history.txt`.

**Raportarea unei probleme:** lasă cardul în SD1 și testează câteva minute sau salvează jurnalul ca mai sus. Apoi deschide un issue cu `RESULT.txt`, folderele `LOG` și `DIAG` și o poză. **Nu urca niciodată `BACKUP` sau `CRASHES`**: conțin programe de fabrică, iar rapoartele de cădere pot conține date personale.

## Restul

Comenzile din `ACTION.txt`, ce se modifică pe unitate, mulțumirile și explicațiile tehnice sunt în [versiunea engleză](README.md#commands-in-actiontxt).

**Licență:** doar uz necomercial, vezi [LICENSE.md](LICENSE.md). Nu vinde modul și nici instalarea lui.
