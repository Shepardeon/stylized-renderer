---
id: 001
title: Projet CMake (MSVC) + GLFW + glad, fenêtre qui s'efface en couleur
milestone: 1
status: en-cours        # en-cours | terminé | abandonné
created: 2026-11-30
base_commit: 22d4a0bf9afc6c20b4b61f1e1cd7b0ee3a463761
---

# Guide 001 — Projet CMake (MSVC) + GLFW + glad, fenêtre qui s'efface en couleur

## TL;DR
Le repo passe de « un README » à un exécutable C++20 compilé par MSVC qui ouvre une fenêtre GLFW avec un
contexte OpenGL 4.6 core et l'efface chaque frame avec une couleur de ton choix. L'approche : un
`CMakeLists.txt` racine, GLFW récupéré par `FetchContent`, glad **généré une fois et versionné** dans
`external/`, et un `CMakePresets.json` pour que Visual Studio (et toi en ligne de commande) utilise
toujours la bonne toolchain.

**Dedans :** toolchain CMake/MSVC, dépendances, fenêtre, contexte GL, chargement des fonctions GL, boucle de rendu, `glClear`.
**Dehors (tâches suivantes) :** debug callback, triangle, shaders, gestion propre du resize.

## Ce que tu vas apprendre
- Le modèle de CMake : *configure* puis *build*, cibles (targets) et propagation des dépendances, build hors source, et comment s'assurer que c'est bien **MSVC** qui compile (et pas MinGW de MSYS2).
- Gérer des dépendances C/C++ sans gestionnaire de paquets : `FetchContent` (récupéré à la configuration) contre le *vendoring* (copié dans le repo).
- Ce qu'est un **contexte OpenGL**, pourquoi il faut un **loader** (glad) et pourquoi l'ordre « créer le contexte → le rendre courant → charger les fonctions » n'est pas négociable.

## Concepts clés

### CMake : configure, build, targets
CMake ne compile rien lui-même : c'est un **générateur de build system**. Il y a deux temps bien distincts :
1. **Configure** (`cmake -S . -B out/build/x`) : CMake lit `CMakeLists.txt`, détecte le compilateur, télécharge
   les dépendances `FetchContent`, et écrit les fichiers d'un *générateur* (ici **Ninja**) dans le dossier de build.
   Le résultat est mis en cache dans `CMakeCache.txt` : le compilateur choisi au premier configure **reste
   figé** tant que tu ne supprimes pas ce dossier.
2. **Build** (`cmake --build out/build/x`) : Ninja appelle `cl.exe`/`link.exe`.

Le CMake moderne raisonne en **targets** : `add_executable(app ...)` et `add_library(glad ...)` créent des cibles ;
`target_link_libraries(app PRIVATE glfw glad)` dit « `app` utilise `glfw` et `glad` ». Les propriétés marquées
`PUBLIC` sur une lib (ex. `target_include_directories(glad PUBLIC include)`) **se propagent** automatiquement à
qui la linke : tu n'as donc jamais à écrire les chemins d'include de GLFW dans ta cible. `PRIVATE` = pour moi
seulement, `PUBLIC` = pour moi et mes utilisateurs, `INTERFACE` = pour mes utilisateurs seulement.

**Le piège de ta machine :** `C:\msys64\mingw64\bin` est dans ton PATH, avec un `cmake` 3.31 et un `ninja`.
Si tu tapes `cmake` dans un terminal quelconque, tu obtiens celui de MSYS2, qui risque de détecter `gcc` (MinGW)
au lieu de `cl`. Visual Studio, lui, utilise **son** CMake (4.2, dans `Common7\IDE\CommonExtensions\Microsoft\CMake`)
et **son** environnement MSVC. Règle : build depuis VS, ou depuis un terminal **« Developer PowerShell for VS »**,
et vérifie toujours la ligne `The CXX compiler identification is MSVC 19.x` dans la sortie du configure.

*Pour creuser :* doc officielle CMake, *Mastering CMake* / tutoriel officiel « CMake Tutorial » (étapes 1 à 3) sur
cmake.org ; doc Microsoft « CMake projects in Visual Studio » (learn.microsoft.com, section C++ › Build).

### Gérer les dépendances : FetchContent vs vendoring
- **`FetchContent`** (module CMake standard) : tu déclares une source (dépôt git + tag, ou URL d'archive), et au
  configure CMake la télécharge dans `<build>/_deps/` puis fait comme si c'était un sous-dossier de ton projet
  (`add_subdirectory`). Les cibles de la dépendance (ex. `glfw`) deviennent disponibles dans ton projet.
  Avantage : rien de lourd dans ton repo. Coût : il faut le réseau au premier configure, et la dépendance doit
  avoir un CMakeLists « bien élevé ».
- **Vendoring** : tu copies les sources dans `external/` et tu les commits. Idéal pour les petits fichiers
  **générés** comme glad (2–3 fichiers), car ça évite de dépendre d'un générateur au moment du build.
- **Épingle toujours une version** (un tag git précis, jamais `master`) : sinon ton build change sous tes pieds.
- Les options d'une dépendance (ex. ne pas compiler les exemples de GLFW) se règlent en **positionnant les variables
  avant** de la rendre disponible.

*Pour creuser :* doc CMake du module `FetchContent` (cmake.org › Documentation › Modules › FetchContent), en
particulier `FetchContent_Declare` et `FetchContent_MakeAvailable`.

### Contexte OpenGL et loader de fonctions ⭐
OpenGL n'est pas une bibliothèque qu'on linke comme les autres : c'est une **spécification** implémentée par le
**driver** du GPU (ici NVIDIA). Deux conséquences :

1. **Le contexte.** Tout appel `gl*` agit sur le *contexte courant* du thread : un objet du driver qui contient
   tout l'état OpenGL (buffers, shaders, couleur de clear…) et qui est attaché à une fenêtre. Sans contexte
   courant, un appel GL ne fait rien ou plante. GLFW crée la fenêtre **et** son contexte ; c'est à ce moment
   qu'on demande *quelle* version d'OpenGL on veut (4.6) et quel **profil** :
   - *core* : uniquement l'API moderne (ce qu'on veut, c'est celle de LearnOpenGL et de la roadmap) ;
   - *compatibility* : garde l'API legacy (`glBegin`…), qu'on ne veut pas voir.
2. **Le loader.** Sous Windows, `opengl32.dll` n'exporte que les fonctions d'**OpenGL 1.1 (1997)**. Toutes les
   fonctions plus récentes (`glCreateBuffers`, `glDebugMessageCallback`…) doivent être **récupérées à l'exécution**
   auprès du driver, par nom, sous forme de pointeurs de fonction. C'est le rôle de **glad** : il déclare un
   pointeur par fonction et une fonction de chargement qui les remplit tous. Il a besoin qu'on lui fournisse
   « comment demander une adresse au driver », et GLFW l'expose de façon portable.

D'où l'ordre imposé : **créer la fenêtre+contexte → rendre le contexte courant → charger glad → seulement ensuite
appeler `gl*`**. L'erreur classique : appeler `glClearColor` avant le chargement → le pointeur vaut `nullptr` →
*access violation* à l'adresse 0 dans le debugger.

*Pour creuser :* OpenGL Wiki (khronos.org/opengl/wiki) pages « OpenGL Loading Library » et « Creating an OpenGL
Context » ; LearnOpenGL, chapitres « Creating a window » et « Hello Window » (learnopengl.com) — attention,
LearnOpenGL utilise **glad 1** (`glad/glad.h`, `gladLoadGLLoader`), toi tu utiliseras **glad 2** (voir plus bas).

### Boucle de rendu et double buffering
Une fenêtre GL a deux images : le *back buffer* où tu dessines et le *front buffer* affiché. Chaque frame :
traiter les événements OS (sinon Windows considère la fenêtre « ne répond pas »), dessiner dans le back buffer,
puis **échanger** (*swap*) les deux. Le **v-sync** (intervalle de swap = 1) cale le swap sur le rafraîchissement
de l'écran : sans lui, ta boucle tourne à des milliers d'images par seconde et fait chauffer la 4060 pour rien.
Ici « dessiner » = juste `glClear` : remplir tout le back buffer avec la couleur définie par `glClearColor`.

*Pour creuser :* GLFW, guide « Getting started » (glfw.org › Documentation), sections sur la boucle de rendu,
`glfwSwapBuffers` et `glfwSwapInterval`.

## Modèle mental
C'est un projet **greenfield** : rien n'existe à part le README. Structure minimale proposée :

```
stylized-renderer/
├─ CMakeLists.txt          ← projet, standard C++, dépendances, cible exécutable
├─ CMakePresets.json       ← "configure en Ninja + cl, Debug, dans out/build/<preset>"
├─ .gitignore              ← out/, .vs/, (build/)
├─ external/
│  └─ glad/                ← généré une fois, versionné
│     ├─ include/glad/gl.h
│     ├─ include/KHR/khrplatform.h
│     └─ src/gl.c          ← du C, pas du C++ !
└─ src/
   └─ main.cpp
```
Pourquoi `src/` et `external/` séparés : ton code d'un côté, le code tiers de l'autre (on ne le modifie jamais,
on le régénère). `shaders/` viendra à la tâche 3.

Graphe des cibles et du flux au lancement :
```
           ┌──────────────┐ PRIVATE ┌──────────┐  (récupéré par FetchContent dans out/build/<preset>/_deps)
           │ app (exe)    │────────▶│ glfw     │
           │ src/main.cpp │────────▶│ glad     │  (external/glad, include PUBLIC)
           └──────────────┘         └──────────┘

main():  glfwInit → hints (4.6, core) → glfwCreateWindow → glfwMakeContextCurrent
         → gladLoadGL(...) → [log GL_VERSION / GL_RENDERER] → swap interval 1
         → boucle { poll events ; glClearColor+glClear ; swap } → destroy window → glfwTerminate
```
Pas besoin de `find_package(OpenGL)` ni de linker `opengl32.lib` : GLFW charge la DLL lui-même, et glad
récupère tout via GLFW.

## Plan

### Étape 1 — Poser la toolchain : CMake + MSVC + « hello world » console
- **Où :** à créer : `CMakeLists.txt`, `CMakePresets.json`, `.gitignore`, `src/main.cpp`.
- **Quoi :** passer de **aucun build** à **un exécutable console compilé par MSVC depuis Visual Studio** (« Fichier › Ouvrir › Dossier »).
- **Pourquoi :** valider la toolchain seule, avant d'ajouter des dépendances. Si quelque chose casse ici, c'est
  la toolchain, pas GLFW. Le preset fixe générateur, compilateur, type de build et dossier de sortie, pour que
  VS et la ligne de commande produisent le même résultat.
- **Attention :**
  - Dans `project(...)`, déclare les langages **C et CXX** : `gl.c` (étape 3) est du C. Avec seulement CXX,
    le fichier est ignoré ou CMake se plaint de ne pas savoir le compiler.
  - Demande C++20 **sur la cible** (feature de compilation), plutôt que via une variable globale.
  - Ton CMake VS est en version 4.x : `cmake_minimum_required` doit déclarer une version récente (≥ 3.24 c'est
    raisonnable ; CMake 4 refuse les projets qui déclarent < 3.5).
  - Si VS te propose de générer un `CMakeSettings.json`, refuse : tu utilises `CMakePresets.json` (VS le détecte tout seul).
- **Résultat intermédiaire :** dans la fenêtre *Sortie › CMake* de VS, tu vois `The CXX compiler identification is MSVC 19.5…`
  et l'exe affiche une ligne dans la console. Commit.

<details><summary>Indice 1 — piste</summary>

Un CMakeLists minimal tient en 4 instructions : version minimale, `project`, `add_executable`, réglage du standard
C++. Pour le preset, regarde le fichier que VS génère quand tu crées un « Nouveau projet CMake » : il contient un
preset Windows `x64-debug` dont tu peux t'inspirer (en ne gardant que l'essentiel).
</details>
<details><summary>Indice 2 — plus précis</summary>

- CMakeLists : `cmake_minimum_required`, `project(<nom> LANGUAGES C CXX)`, `add_executable(<cible> src/main.cpp)`,
  `target_compile_features(<cible> PRIVATE cxx_std_20)`.
- Preset (format JSON, `"version": 3` ou plus) : un `configurePresets` avec `generator: "Ninja"`,
  `binaryDir: "${sourceDir}/out/build/${presetName}"`, `cacheVariables` qui fixent `CMAKE_BUILD_TYPE`,
  `CMAKE_C_COMPILER` et `CMAKE_CXX_COMPILER` à `cl`, et un bloc `architecture` `{ "value": "x64", "strategy": "external" }`
  (c'est ce qui dit à VS de préparer l'environnement MSVC x64 avant d'appeler CMake).
- Optionnel mais pratique : un `buildPresets` qui référence ce configure preset, pour pouvoir faire `cmake --build --preset <nom>`.
</details>
<details><summary>Indice 3 — pseudo-code</summary>

```
CMakeLists.txt
  minimum = 3.24 (ou plus)
  projet "stylized-renderer", langages C et C++
  exécutable "stylized-renderer" ← src/main.cpp
  sur cette cible : exiger C++20

CMakePresets.json
  version 3+
  configure preset "x64-debug":
     Ninja, binaryDir = <source>/out/build/x64-debug
     cache: BUILD_TYPE=Debug, C/CXX compiler = cl
     architecture x64, strategy external
  build preset "x64-debug" → configurePreset "x64-debug"

.gitignore : out/  .vs/
```
</details>

### Étape 2 — Récupérer GLFW avec FetchContent et ouvrir une fenêtre
- **Où :** `CMakeLists.txt` (bloc dépendances, **avant** `add_executable` ou au moins avant le `target_link_libraries`) ; `src/main.cpp` → `main()`.
- **Quoi :** passer de **console seule** à **une fenêtre vide qui reste ouverte jusqu'à ce qu'on la ferme**.
- **Pourquoi :** isoler la mécanique `FetchContent` et le cycle de vie GLFW (init → fenêtre → boucle → nettoyage)
  avant d'y ajouter OpenGL.
- **Attention :**
  - **Épingle GLFW 3.4** (tag `3.4`). Elle a un `cmake_minimum_required` compatible CMake 4. Les versions plus
    anciennes peuvent faire échouer le configure avec « Compatibility with CMake < 3.5 has been removed ».
  - Désactive ce que GLFW construit par défaut et dont tu n'as pas besoin (docs, tests, exemples, install) :
    ses options s'appellent `GLFW_BUILD_DOCS`, `GLFW_BUILD_TESTS`, `GLFW_BUILD_EXAMPLES`, `GLFW_INSTALL`.
    Elles doivent être positionnées **avant** `FetchContent_MakeAvailable`.
  - Le premier configure clone le dépôt : c'est lent. `GIT_SHALLOW TRUE` évite de récupérer tout l'historique.
  - **Inclusion des headers :** GLFW inclut par défaut le header OpenGL du système, ce qui entrera en conflit
    avec glad à l'étape 3. Prends tout de suite la bonne habitude : définis `GLFW_INCLUDE_NONE` avant
    `#include <GLFW/glfw3.h>` (ou inclus glad en premier, mais la macro est plus robuste).
  - Installe un *error callback* GLFW **avant** `glfwInit` : c'est ton seul moyen de savoir *pourquoi* une
    création de fenêtre échoue. Teste aussi les retours de `glfwInit` et de `glfwCreateWindow`.
- **Résultat intermédiaire :** une fenêtre (contenu noir ou indéfini) s'ouvre, se déplace, se ferme avec la croix,
  et le programme se termine avec le code 0. Dans `out/build/x64-debug/_deps/`, tu vois `glfw-src` et `glfw-build`.

<details><summary>Indice 1 — piste</summary>

Trois morceaux CMake : inclure le module `FetchContent`, *déclarer* GLFW (où le trouver, quelle version),
le *rendre disponible*. Ensuite la cible `glfw` existe : linke-la à ton exe. Côté C++, une boucle qui tourne
tant que la fenêtre n'est pas marquée « doit se fermer », en traitant les événements à chaque tour.
</details>
<details><summary>Indice 2 — plus précis</summary>

Forme des API (pas le code final) :
```cmake
include(FetchContent)
FetchContent_Declare(<nom> GIT_REPOSITORY <url> GIT_TAG <tag> GIT_SHALLOW TRUE)
FetchContent_MakeAvailable(<nom>)
```
Dépôt : `https://github.com/glfw/glfw.git`. Pour les options GLFW : `set(<OPTION> OFF CACHE BOOL "" FORCE)`
avant `MakeAvailable`.

Côté GLFW : `glfwSetErrorCallback`, `glfwInit`, `glfwCreateWindow(width, height, title, nullptr, nullptr)`,
`glfwWindowShouldClose`, `glfwPollEvents`, `glfwDestroyWindow`, `glfwTerminate`.
</details>
<details><summary>Indice 3 — pseudo-code</summary>

```
error callback → afficher le code et la description sur stderr
installer le callback
si glfwInit échoue → retourner 1
window = créer fenêtre 1280x720 "stylized-renderer"
si window nul → glfwTerminate, retourner 1
tant que la fenêtre ne doit pas se fermer:
    traiter les événements
détruire window ; glfwTerminate ; retourner 0
```
</details>

### Étape 3 — Générer et intégrer glad, créer un contexte OpenGL 4.6 core ⭐ étape porteuse
- **Où :** à créer : `external/glad/` (fichiers générés) ; `CMakeLists.txt` (une cible `glad`) ; `src/main.cpp` → `main()`, entre la création de la fenêtre et la boucle.
- **Quoi :** passer d'**une fenêtre sans OpenGL utilisable** à **un contexte 4.6 core courant, avec toutes les fonctions GL chargées**, et la version et le GPU affichés dans la console.
- **Pourquoi :** c'est le cœur de la tâche (voir *Contexte OpenGL et loader*). Tout le reste du projet repose
  sur ce contrat : un contexte courant dont les fonctions ont été chargées.
- **Comment générer glad 2 :** générateur web `https://gen.glad.sh/` → *Generator* : C/C++ ; *APIs* : `gl` version
  **4.6**, profil **core** ; pas d'extension, pas d'option particulière (en particulier pas l'option *loader* :
  c'est GLFW qui fournit le moyen de demander les adresses au driver). *Generate*, télécharge le zip, place son
  contenu (`include/` et `src/`) dans `external/glad/`. Note dans un commentaire du CMakeLists (ou un petit README dans `external/glad/`)
  les paramètres utilisés, pour pouvoir régénérer à l'identique.
- **Attention :**
  - La cible `glad` est une **bibliothèque statique** dont le dossier `include` est **`PUBLIC`** : c'est ce qui
    permet à ton exe de faire `#include <glad/gl.h>` sans rien configurer d'autre.
  - **glad 2 ≠ glad 1** : le header est `glad/gl.h` (pas `glad/glad.h`) et la fonction de chargement est
    `gladLoadGL`, qui prend directement `glfwGetProcAddress` et **retourne la version chargée** (0 = échec).
    Les tutoriels LearnOpenGL montrent l'API de glad 1, ne les copie pas tels quels.
  - Les *window hints* (version majeure/mineure, profil) se posent **avant** `glfwCreateWindow` : ils configurent
    la *prochaine* fenêtre créée. Les poser après ne fait rien, sans aucune erreur.
  - `gladLoadGL` doit être appelé **après** `glfwMakeContextCurrent`. Si tu inverses, la fonction échoue (ou
    tu obtiens des pointeurs nuls qui crasheront au premier `gl*`).
  - Ne demande pas encore de contexte *debug* : c'est l'objet de la tâche suivante.
- **Résultat intermédiaire :** la console affiche quelque chose comme `OpenGL 4.6.0 NVIDIA …` et `NVIDIA GeForce RTX 4060 …/PCIe/SSE2`.
  Si tu vois un autre GPU (ex. Intel/AMD intégré sur un portable), il faudra forcer le GPU NVIDIA : signale-le
  au debrief.

<details><summary>Indice 1 — piste</summary>

Côté CMake : une lib à partir du seul `.c` généré, avec son dossier d'include exposé, puis ajoutée à la liste
des libs de ton exe. Côté C++ : trois choses dans l'ordre — décrire le contexte voulu (hints), le rendre courant,
charger les fonctions — puis vérifier en interrogeant le driver sur sa version.
</details>
<details><summary>Indice 2 — plus précis</summary>

- CMake : `add_library(glad STATIC external/glad/src/gl.c)` + `target_include_directories(glad PUBLIC external/glad/include)` ;
  ajoute `glad` au `target_link_libraries` de l'exe.
- Hints GLFW : `GLFW_CONTEXT_VERSION_MAJOR`, `GLFW_CONTEXT_VERSION_MINOR`, `GLFW_OPENGL_PROFILE` = `GLFW_OPENGL_CORE_PROFILE`, via `glfwWindowHint`.
- Forme de l'API glad 2 :
  ```c
  int version = gladLoadGL(glfwGetProcAddress);   // 0 = échec
  GLAD_VERSION_MAJOR(version); GLAD_VERSION_MINOR(version);
  ```
- Infos driver : `glGetString(GL_VERSION)` et `glGetString(GL_RENDERER)` (retournent un `const GLubyte*`, à caster en `const char*` pour l'afficher).
</details>
<details><summary>Indice 3 — pseudo-code</summary>

```
(includes : glad/gl.h, puis GLFW avec GLFW_INCLUDE_NONE défini)
... glfwInit OK ...
hint version 4.6, profil core
window = créer fenêtre
rendre le contexte de window courant
version = charger glad avec la fonction d'adresse de GLFW
si version == 0 → message d'erreur, nettoyer, retourner 1
afficher GL_VERSION et GL_RENDERER
(boucle de l'étape 2)
```
</details>

### Étape 4 — Boucle de rendu : effacer en couleur, swap, v-sync, Échap
- **Où :** `src/main.cpp` → la boucle de `main()`, et juste avant (réglage du swap interval).
- **Quoi :** passer d'**une fenêtre au contenu indéfini** à **une fenêtre remplie de ta couleur à chaque frame**, synchronisée sur l'écran, qu'on peut fermer avec Échap.
- **Pourquoi :** c'est la boucle qui accueillera tout le rendu du projet (triangle, scène, post-process). Elle
  doit être correcte dès maintenant : événements, dessin, swap.
- **Attention :**
  - Sans **swap**, tu dessines dans le back buffer mais rien ne s'affiche jamais.
  - `glClearColor` ne fait que **régler** une couleur (un état du contexte) ; c'est `glClear` qui remplit
    le buffer. Les deux sont nécessaires, et seul le second doit forcément tourner à chaque frame.
  - Le swap interval s'applique au **contexte courant** : il se règle après `glfwMakeContextCurrent`.
  - Ouvre le gestionnaire des tâches : avec le v-sync, l'usage GPU doit rester faible. Sans, il grimpe.
- **Résultat intermédiaire = résultat final :** une fenêtre de la couleur choisie ; changer la couleur dans le code
  puis relancer change le rendu ; Échap ou la croix ferment proprement.

<details><summary>Indice 1 — piste</summary>

Dans la boucle : événements, puis effacer, puis présenter l'image. Pour Échap, demande à GLFW l'état de la touche
à chaque frame, ou installe un callback clavier, et marque la fenêtre comme « doit se fermer ».
</details>
<details><summary>Indice 2 — plus précis</summary>

API : `glfwSwapInterval(1)`, `glClearColor(r, g, b, a)` (floats entre 0 et 1), `glClear(GL_COLOR_BUFFER_BIT)`,
`glfwSwapBuffers(window)`, `glfwGetKey(window, GLFW_KEY_ESCAPE) == GLFW_PRESS`,
`glfwSetWindowShouldClose(window, GLFW_TRUE)`.
</details>
<details><summary>Indice 3 — pseudo-code</summary>

```
swap interval = 1
tant que la fenêtre ne doit pas se fermer:
    traiter les événements
    si Échap pressé → marquer la fenêtre « doit se fermer »
    couleur de clear = (ta couleur)
    effacer le buffer couleur
    échanger les buffers
```
</details>

## Vérification
- **Depuis VS :** *Fichier › Ouvrir › Dossier* sur le repo → le preset `x64-debug` est sélectionné → *Générer
  tout* → lancer la cible `stylized-renderer`.
- **Depuis un terminal** (Developer PowerShell for VS, **pas** un terminal où `cmake` pointe vers MSYS2 ; vérifie
  avec `Get-Command cmake` qu'il est sous `Microsoft Visual Studio\18\...`) :
  `cmake --preset x64-debug` puis `cmake --build --preset x64-debug`.
- **Test de reproductibilité :** supprime `out/`, reconfigure, rebuild : ça doit marcher sans intervention
  (GLFW est re-téléchargé, glad est dans le repo).
- **Ce que tu dois observer :**
  - dans la sortie du configure : `The C compiler identification is MSVC …` **et** `The CXX compiler identification is MSVC …` ;
  - dans la console de l'exe : une version `4.6…` et le renderer `NVIDIA GeForce RTX 4060…` ;
  - une fenêtre de ta couleur ; Échap la ferme ; code de sortie 0 dans la sortie de VS ;
  - `git status` ne montre ni `out/` ni `.vs/`.
- **La tâche est finie quand :** tout ce qui précède est vrai **et** tu sais expliquer avec tes mots (1) pourquoi
  `gladLoadGL` doit venir après `glfwMakeContextCurrent`, (2) ce que `PUBLIC` change dans `target_include_directories(glad …)`,
  (3) où vivent les sources de GLFW et quand elles sont téléchargées. Commit.

## Décisions ouvertes
- **Comment intégrer glad :** (A) **générer une fois avec gen.glad.sh et versionner dans `external/glad/`** ;
  (B) `FetchContent` du dépôt glad + sa fonction CMake `glad_add_library`, qui génère le loader au configure.
  *Recommandé : A.* La roadmap dit « glad via `FetchContent` », mais B exige Python **avec `jinja2`** à chaque
  configure à partir de zéro. Or `jinja2` n'est installé dans aucun de tes deux Pythons, et `find_package(Python)`
  pourrait tomber sur celui de MSYS2 : exactement le mélange de toolchains à éviter. Les fichiers générés sont petits
  et stables, et c'est la pratique la plus courante. GLFW, lui, reste en `FetchContent`.
- **Configuration VS :** (A) `CMakePresets.json` ; (B) laisser VS générer un `CMakeSettings.json`. *Recommandé : A* :
  c'est le format standard de CMake (VS le met en avant), il fonctionne aussi en ligne de commande, et il fige
  le compilateur `cl`.
- **Source de GLFW :** (A) `GIT_REPOSITORY` + `GIT_TAG 3.4` + `GIT_SHALLOW` ; (B) `URL` de l'archive source de la
  release 3.4 (page *Releases* du dépôt GitHub glfw) avec son hash. *Recommandé : A* pour la lisibilité ; B est plus
  rapide et ne dépend pas de git, à envisager si le premier configure t'agace.

## Pour aller plus loin (optionnel)
- Activer un niveau d'avertissements élevé sur **ta** cible seulement (`/W4` pour MSVC via `target_compile_options`)
  sans l'imposer à GLFW/glad : bonne illustration de l'intérêt du scope par cible.
- Ajouter un preset `x64-release` et comparer la taille de l'exe et le temps de démarrage.
- Afficher la taille du **framebuffer** (`glfwGetFramebufferSize`) à côté de celle de la **fenêtre** (`glfwGetWindowSize`)
  avec une mise à l'échelle Windows à 125 % ou 150 % : elles diffèrent. Ça comptera dès le triangle (viewport) et au
  jalon 3 (resize).
- Une petite structure RAII qui appelle `glfwTerminate` dans son destructeur, pour ne plus avoir à le faire à chaque `return` d'erreur.

<!-- La section « ## Debrief » est ajoutée ici par /debrief. -->
