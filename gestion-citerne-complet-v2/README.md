# Gestion automatisée et supervision d'une citerne (ESP32)

Projet réalisé dans le cadre du **BTS CIEL – Option B**.  
L'objectif est de surveiller le niveau d'eau d'une citerne à l'aide de trois détecteurs (`N1`, `N2`, `N3`) afin de piloter automatiquement deux pompes de vidange, déclencher une alarme locale en cas de niveau critique et proposer une page Web consultative hébergée par l'ESP32.

**Lien vers la simulation Mokxi :** https://app.mokxi.com/p/wu903ZYUOd8c37sP

---

## 1. Chaîne d'information et chaîne d'énergie

```mermaid
flowchart LR
    subgraph Info ["Chaîne d'information"]
        direction LR
        A["Acquérir<br/>Détecteurs N1, N2, N3<br/>(INPUT_PULLUP)"] --> T["Traiter<br/>ESP32 DevKit V1<br/>Logique & sécurité"]
        T --> C["Communiquer<br/>LCD I²C (0x27), V1, BZ1<br/>Serveur Web HTTP"]
    end

    subgraph Energie ["Chaîne d'énergie"]
        direction LR
        AL["Alimenter<br/>5 V DC"] --> D["Distribuer<br/>2 Relais 5 V (NO/COM)"]
        D --> CV["Convertir<br/>Pompes P1 et P2"]
    end

    T -->|"Ordres 3,3 V (D25 / D18)"| D
```

---

## 2. Schéma de câblage (Simulation Mokxi)

![Schéma de câblage Mokxi](images/schema_cablage_mokxi.png)

### Tableau des Entrées / Sorties (ESP32 DevKit V1)

| Repère | Composant | Type | Broche ESP32 | État actif / Remarque |
| :--- | :--- | :--- | :--- | :--- |
| **N1** | Détecteur niveau 1 (bas) | Entrée | `D4` | `INPUT_PULLUP` (actif à `LOW` vers GND) |
| **N2** | Détecteur niveau 2 | Entrée | `D27` | `INPUT_PULLUP` (actif à `LOW` vers GND) |
| **N3** | Détecteur niveau 3 (critique) | Entrée | `D14` | `INPUT_PULLUP` (actif à `LOW` vers GND) |
| **P1** | Pompe 1 + LED verte 1 + Relais 1 | Sortie | `D25` | Actif à `HIGH` (3,3 V) |
| **P2** | Pompe 2 + LED verte 2 + Relais 2 | Sortie | `D18` | Actif à `HIGH` (3,3 V) |
| **V1** | Voyant rouge d'alarme | Sortie | `D19` | Actif à `HIGH` (3,3 V) |
| **BZ1** | Buzzer / sirène | Sortie | `D5` | Actif à `HIGH` (3,3 V) |
| **LCD** | Afficheur LCD 16 × 2 | Bus I²C | `D21` (SDA) / `D22` (SCL) | Adresse `0x27`, alimenté en 5 V (`VIN`) |

* **Entrées en `INPUT_PULLUP` :** la résistance interne évite les états flottants. Un contact fermé vers `GND` est lu à `LOW` puis converti en variable logique (`true`) dans le programme.
* **Bus I²C :** limite le câblage du LCD à deux fils (`SDA` pour les données, `SCL` pour l'horloge).
* **Relais 5 V :** assurent l'interface de puissance, les sorties GPIO 3,3 V de l'ESP32 ne pouvant pas alimenter directement des moteurs.

---

## 3. Fonctionnement et état sûr

| État | N1, N2, N3 | Pompe 1 | Pompe 2 | Voyant V1 | Sirène BZ1 | Affichage LCD |
| :--- | :---: | :---: | :---: | :---: | :---: | :--- |
| **Niveau 0 – Bas** | `0, 0, 0` | OFF | OFF | OFF | OFF | `CITERNE:NIVEAU 0` / `P1:OFF P2:OFF` |
| **Niveau 1** | `1, 0, 0` | **ON** | OFF | OFF | OFF | `CITERNE:NIVEAU 1` / `P1:ON  P2:OFF` |
| **Niveau 2** | `1, 1, 0` | **ON** | **ON** | OFF | OFF | `CITERNE:NIVEAU 2` / `P1:ON  P2:ON` |
| **Niveau critique** | `1, 1, 1` | **ON** | **ON** | **ON** | **ON** | `ALERTE CRITIQUE!` / `P1:ON P2:ON ALM!` |
| **Défaut capteur** | ex. `0, 1, 0` | **ON** | **ON** | **ON** | **ON** | `ERREUR NIVEAU   ` / `DEFAUT CAPTEUR` |

**Choix de l'état sûr :** les seules combinaisons cohérentes sont `000`, `100`, `110` et `111`. Si une combinaison impossible apparaît (par exemple `N2` actif sans `N1`), le système signale un défaut capteur et active les deux pompes ainsi que l'alarme pour éviter tout risque de débordement.

---

## 4. Organisation du dépôt et du code

* `sketch.ino` : programme complet ESP32 (automatisme, LCD I²C, serveur HTTP et API JSON `/api/status`).
* `index.html` : page Web consultative de supervision (actualisation toutes les secondes, sans commande manuelle).
* `Compte_Rendu_TP_Gestion_Citerne_ESP32.docx` : compte rendu complet du TP.
* `images/schema_cablage_mokxi.png` : capture du câblage complet sous Mokxi.

Le code `sketch.ino` est structuré en fonctions dédiées : `lireDetecteurs()`, `evaluerLogique()`, `piloterSorties()`, `actualiserLCD()`, `envoyerPageWeb()` et `envoyerApiStatus()`.  
*Sécurité : aucun mot de passe Wi-Fi réel n'est présent dans ce dépôt (utilisation d'identifiants de test `Wokwi-GUEST`).*

---

## 5. Validation (8 essais)

| Essai | N1, N2, N3 | Résultat observé | Statut |
| :--- | :---: | :--- | :---: |
| 1. Niveau 0 | `0, 0, 0` | Tout OFF | Conforme |
| 2. Niveau 1 | `1, 0, 0` | P1 ON (LED1 + Relais1 + Pompe1), P2 OFF | Conforme |
| 3. Niveau 2 | `1, 1, 0` | P1 ON, P2 ON, Alarme OFF | Conforme |
| 4. Niveau critique | `1, 1, 1` | P1 ON, P2 ON, V1 ON, BZ1 ON, LCD `ALERTE CRITIQUE!` | Conforme |
| 5. Retour 3 → 2 | `1, 1, 0` | Alarme coupée, P1 et P2 maintenues | Conforme |
| 6. Retour 2 → 1 | `1, 0, 0` | P2 arrêtée, P1 maintenue | Conforme |
| 7. Retour 1 → 0 | `0, 0, 0` | Arrêt complet | Conforme |
| 8. État incohérent | `0, 1, 0` | Défaut détecté, LCD `ERREUR NIVEAU`, état sûr appliqué | Conforme |

---

## 6. Lancer le projet et précautions réelles

* **En simulation :** ouvrir le lien Mokxi, cliquer sur **Start** et basculer les interrupteurs `N1`, `N2`, `N3` (gauche = 1, droite = 0).
* **Supervision Web :** dans la version gratuite de Mokxi utilisée, la pile Wi-Fi virtuelle n'est pas active. Le serveur HTTP (`/` et `/api/status`) est prêt à être testé directement sur une carte ESP32 réelle.
* **Précautions sur montage réel :** utiliser une alimentation basse tension dédiée (5 V–12 V DC) pour les pompes via les relais, prévoir une protection contre les surtensions inductives (diode de roue libre) et ne jamais raccorder de pompe secteur 230 V.
