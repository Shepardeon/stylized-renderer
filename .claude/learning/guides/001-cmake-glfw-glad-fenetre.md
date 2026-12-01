---
id: 001
title: Projet CMake (MSVC) + GLFW + glad, fenêtre qui s'efface en couleur
milestone: 1
status: terminé         # en-cours | terminé | abandonné
created: 2026-11-30
base_commit: 22d4a0bf9afc6c20b4b61f1e1cd7b0ee3a463761
---

# Guide 001 — Projet CMake (MSVC) + GLFW + glad, fenêtre qui s'efface en couleur

## TL;DR
Le repo passe de « un README » à un exécutable C++20 compilé par MSVC qui ouvre une fenêtre GLFW avec un
contexte OpenGL 4.6 core et l'efface chaque frame avec une couleur de ton choix. L'approche : un
`CMakeLists.txt` racine, GLFW récupéré par `FetchContent`, glad **généré une fois et versionné** dans
`external/`, et un `CMakePresets.json` pour que VS Code (extension CMake Tools) et la ligne de commande
utilisent toujours la bonne toolchain.

> *Révisé le 2026-11-30 :* l'éditeur est **VS Code + CMake Tools** (et non l'IDE Visual Studio). Visual Studio 2026
> ne sert plus qu'à **fournir** la toolchain : `cl.exe`, `link.exe`, et son CMake 4.2 avec Ninja.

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

**Le piège de ta machine (VS Code + MSYS2) :** trois choses doivent être résolues correctement, et aucune ne l'est par défaut.

| Quoi | Qui le choisit | Par défaut chez toi | Ce qu'on veut |
|---|---|---|---|
| L'exécutable `cmake` | CMake Tools, réglage `cmake.cmakePath` (défaut : `cmake` cherché dans le PATH) | `C:\msys64\mingw64\bin\cmake.exe` (3.31) ❌ | `C:\Program Files\Microsoft Visual Studio\18\Community\Common7\IDE\CommonExtensions\Microsoft\CMake\CMake\bin\cmake.exe` (4.2) |
| Le compilateur | ton preset (`CMAKE_C/CXX_COMPILER`) | rien de fixé → CMake prend ce qu'il trouve (souvent `gcc` de MSYS2) | `cl` |
| L'environnement MSVC (`INCLUDE`, `LIB`, PATH vers `cl.exe`) | CMake Tools le prépare **si** le preset utilise `cl` et déclare `architecture` en stratégie `external` | VS Code n'est pas lancé depuis un « Developer Prompt », donc `cl` est introuvable ❌ | x64 |

Pourquoi c'est piégeux : VS Code n'est pas un IDE C++, c'est un éditeur. C'est l'extension CMake Tools qui
appelle CMake. Contrairement à l'IDE Visual Studio, elle ne sait pas toute seule que tu veux la toolchain de VS 2026.
Règle : vérifie **toujours** dans le panneau *Output › CMake/Build* de VS Code le chemin du `cmake` lancé et la ligne
`The CXX compiler identification is MSVC 19.x`.

Le terminal intégré de VS Code hérite aussi de ton PATH : un `cmake` tapé dedans, c'est encore MSYS2. Pour la ligne
de commande, utilise la **Developer PowerShell for VS 2026** (menu Démarrer), ou appelle le `cmake.exe` de VS par son chemin complet.

*Pour creuser :* doc officielle CMake, tutoriel officiel « CMake Tutorial » (étapes 1 à 3) sur cmake.org ; doc
VS Code « Configure VS Code for Microsoft C++ » (code.visualstudio.com › Docs › C++) ; doc de l'extension CMake Tools,
page « Configure and build with CMake Presets » (dossier `docs/` du dépôt GitHub `microsoft/vscode-cmake-tools`).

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
├─ .gitignore              ← out/, .vscode/, (build/)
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

> **Niveau de guidage (révisé le 2026-11-30, à ta demande) : direct.**
> - **Outillage et boilerplate** (CMake, presets, `.gitignore`, réglages VS Code) : je te donne une **référence
>   commentée complète**. Ton travail : la taper ou l'adapter, et pouvoir expliquer chaque ligne.
> - **Code du domaine** (GLFW, glad, appels GL) : je te donne **la séquence exacte des appels dans l'ordre**, en
>   clair, et tu écris le C++. Un squelette en pseudo-code reste replié pour le cas où tu bloques.

### Étape 1 — Poser la toolchain : CMake + MSVC + « hello world » console
- **Où :** `CMakeLists.txt`, `CMakePresets.json`, `.gitignore`, `src/main.cpp` (déjà commencés) ; réglages **utilisateur** de VS Code.
- **Quoi :** obtenir un exécutable console compilé par **MSVC**, configuré par le **CMake de VS 2026**, piloté depuis VS Code.
- **Pourquoi :** valider la toolchain seule avant d'ajouter des dépendances. Si ça casse ici, c'est la toolchain, pas GLFW.

**Fais ceci :**
1. VS Code → `Ctrl+,` → cherche `cmake.cmakePath` → mets
   `C:\Program Files\Microsoft Visual Studio\18\Community\Common7\IDE\CommonExtensions\Microsoft\CMake\CMake\bin\cmake.exe`.
2. Réécris `CMakeLists.txt` d'après la référence ci-dessous.
3. Remplis `CMakePresets.json` d'après la référence ci-dessous.
4. `.gitignore` : `out/` et `.vscode/` (garde `build/` si tu veux, retire `.vs/` qui concerne l'IDE Visual Studio).
5. `Ctrl+Shift+P` → **CMake: Select Configure Preset** → `x64-debug` → **CMake: Delete Cache and Reconfigure**
   → **CMake: Build** (`F7`) → **CMake: Run Without Debugging**.

**Référence `CMakeLists.txt` (étape 1) :**
```cmake
# Version minimale de CMake. Elle fixe aussi les "policies" : les comportements de CMake
# sont ceux de cette version. 4.2 = celle de VS 2026 (le CMake 3.31 de MSYS2 sera refusé).
cmake_minimum_required(VERSION 4.2)

# Nom du projet + langages compilés. C est indispensable pour glad (gl.c, étape 3),
# CXX pour notre code. C'est ici que CMake détecte les compilateurs.
project(stylized-renderer LANGUAGES C CXX)

# Notre exécutable (une "target"), sources listées explicitement.
add_executable(stylized-renderer
    src/main.cpp
)

# C++20, pour CETTE cible uniquement (GLFW et glad garderont leurs propres réglages).
target_compile_features(stylized-renderer PRIVATE cxx_std_20)
```

**Ce qui change par rapport à ton CMakeLists repris d'un autre projet :**

| Ta ligne | Ce qu'elle fait vraiment | Verdict |
|---|---|---|
| `cmake_minimum_required(VERSION 4.2.3)` | Exige CMake ≥ 4.2.3 et active ses policies | OK ; `4.2` suffit (le patch n'apporte rien) |
| `project(... VERSION 1.0.0 DESCRIPTION ...)` | Métadonnées : remplit `PROJECT_VERSION`, etc. | Inoffensif, garde-les si tu veux |
| `set(CMAKE_C_STANDARD 23)` + `_REQUIRED` | Valeur **par défaut pour toutes les cibles créées ensuite**, y compris GLFW et glad | À retirer : imposer C23 à du code tiers ne sert à rien |
| `set(CMAKE_CXX_STANDARD 20)` + `_REQUIRED` | Pareil en C++ | À remplacer par `target_compile_features` (portée = ta cible) |
| `set(CMAKE_*_EXTENSIONS OFF)` | Choisit `-std=c++20` plutôt que `-std=gnu++20` sur GCC/Clang | Sans effet avec MSVC, inutile ici |
| `file(GLOB_RECURSE src ... "*.cpp")` | Cherche dans **tout** le repo, y compris `out/` | ❌ Cause du `LNK2005 main déjà défini` |
| `target_include_directories(... PRIVATE src)` | Permet `#include "x/y.h"` relatif à `src/` | Inutile pour l'instant ; à remettre quand tu auras des sous-dossiers |

**Référence `CMakePresets.json` :**
```json
{
  "version": 3,
  "configurePresets": [
    {
      "name": "x64-debug",
      "displayName": "x64 Debug (MSVC)",
      "generator": "Ninja",
      "binaryDir": "${sourceDir}/out/build/${presetName}",
      "architecture": { "value": "x64", "strategy": "external" },
      "cacheVariables": {
        "CMAKE_BUILD_TYPE": "Debug",
        "CMAKE_C_COMPILER": "cl",
        "CMAKE_CXX_COMPILER": "cl"
      }
    }
  ],
  "buildPresets": [
    { "name": "x64-debug", "configurePreset": "x64-debug" }
  ]
}
```
- `version: 3` : format de presets compris par CMake ≥ 3.21.
- `generator: "Ninja"` : CMake écrit des fichiers Ninja, et Ninja appelle `cl.exe`.
- `binaryDir` : un dossier de build par preset, hors de tes sources (mais dans le repo, d'où le `.gitignore`).
- `architecture` + `"strategy": "external"` : « CMake, ne gère pas l'architecture toi-même ». C'est le signal pour
  que **CMake Tools** charge l'environnement MSVC x64 de VS 2026 (PATH vers `cl`, `INCLUDE`, `LIB`) avant d'appeler CMake.
- `cacheVariables` : équivalent de `-DNOM=valeur`, figé dans `CMakeCache.txt` au premier configure.
- `buildPresets` : permet `cmake --build --preset x64-debug` en ligne de commande.

**Erreurs fréquentes → cause :**

| Symptôme | Cause probable |
|---|---|
| CMake Tools demande « Select a kit » | `CMakePresets.json` absent, vide ou JSON invalide |
| `CMake 4.2 or higher is required. You are running version 3.31.5` | `cmake.cmakePath` non réglé → CMake de MSYS2 |
| `No CMAKE_CXX_COMPILER could be found` / `cl` introuvable | Environnement MSVC non chargé : vérifie le bloc `architecture` du preset |
| `The CXX compiler identification is GNU` | Compilateur non fixé ou mauvais `cmake` ; supprime `out/` et reconfigure |
| `LNK2005 main déjà défini` | Un glob récursif ramasse les fichiers de `out/` |

- **Résultat intermédiaire :** *Output › CMake/Build* montre le chemin du `cmake.exe` de VS et
  `The CXX compiler identification is MSVC 19.51…` ; l'exe affiche `Hello World!`. **Commit.**

### Étape 2 — Récupérer GLFW avec FetchContent et ouvrir une fenêtre
- **Où :** `CMakeLists.txt` (après `project`, avant ou après `add_executable` : seul compte que la cible `glfw`
  existe au moment du `target_link_libraries`) ; `src/main.cpp`.
- **Quoi :** une fenêtre vide qui reste ouverte jusqu'à ce qu'on la ferme.
- **Pourquoi :** isoler la mécanique `FetchContent` et le cycle de vie GLFW avant d'y ajouter OpenGL.

**Référence à ajouter au `CMakeLists.txt` :**
```cmake
include(FetchContent)   # module standard de CMake

# Options de GLFW : à poser AVANT FetchContent_MakeAvailable, sinon GLFW lit ses valeurs par défaut.
set(GLFW_BUILD_DOCS     OFF CACHE BOOL "" FORCE)
set(GLFW_BUILD_TESTS    OFF CACHE BOOL "" FORCE)
set(GLFW_BUILD_EXAMPLES OFF CACHE BOOL "" FORCE)
set(GLFW_INSTALL        OFF CACHE BOOL "" FORCE)

# "Où trouver GLFW et quelle version" : rien n'est téléchargé à cette ligne.
FetchContent_Declare(glfw
    GIT_REPOSITORY https://github.com/glfw/glfw.git
    GIT_TAG        3.4      # version épinglée : jamais une branche
    GIT_SHALLOW    TRUE     # pas d'historique git, clone plus rapide
)
# Télécharge (au premier configure) dans out/build/<preset>/_deps/, puis fait l'équivalent d'un
# add_subdirectory : la cible `glfw` existe désormais dans notre projet.
FetchContent_MakeAvailable(glfw)

# (après add_executable)
target_link_libraries(stylized-renderer PRIVATE glfw)
```
`target_link_libraries` fait plus que linker : comme la cible `glfw` déclare ses dossiers d'include en `PUBLIC`,
ton exe les reçoit automatiquement. C'est pour ça que `#include <GLFW/glfw3.h>` marchera sans autre configuration.

**Séquence d'appels à écrire dans `main()` :**
1. `#define GLFW_INCLUDE_NONE` puis `#include <GLFW/glfw3.h>`. La macro empêche GLFW d'inclure le header OpenGL
   du système, qui entrerait en conflit avec glad à l'étape 3.
2. `glfwSetErrorCallback(fn)`, **avant** `glfwInit`. `fn` a la signature `void fn(int error_code, const char* description)` :
   affiche les deux sur `stderr`. Sans ce callback, un échec de GLFW est muet.
3. `glfwInit()` : retourne `GLFW_FALSE` en cas d'échec → `return 1`.
4. `GLFWwindow* window = glfwCreateWindow(1280, 720, "stylized-renderer", nullptr, nullptr);`
   → si `nullptr` : `glfwTerminate()` puis `return 1`.
5. Boucle : `while (!glfwWindowShouldClose(window)) { glfwPollEvents(); }`.
6. Après la boucle : `glfwDestroyWindow(window); glfwTerminate();` → `return 0`.

- **Attention :** le premier configure clone GLFW, ça prend quelques secondes de plus. Si CMake affiche une erreur
  dans `_deps/glfw-src/CMakeLists.txt`, vérifie le tag (`3.4`) : les versions plus anciennes ne passent pas avec CMake 4.
- **Résultat intermédiaire :** une fenêtre (contenu noir ou indéfini, c'est normal : on ne dessine rien) s'ouvre et
  se ferme avec la croix ; code de sortie 0. `out/build/x64-debug/_deps/` contient `glfw-src` et `glfw-build`. **Commit.**

<details><summary>Si tu bloques — squelette</summary>

```
callback d'erreur(code, description) → fprintf(stderr, ...)

main:
    glfwSetErrorCallback(callback)
    si !glfwInit() → return 1
    window = glfwCreateWindow(...)
    si !window → glfwTerminate(); return 1
    tant que !glfwWindowShouldClose(window):
        glfwPollEvents()
    glfwDestroyWindow(window); glfwTerminate(); return 0
```
</details>

### Étape 3 — Générer et intégrer glad, créer un contexte OpenGL 4.6 core ⭐ étape porteuse
- **Où :** `external/glad/` (fichiers générés) ; `CMakeLists.txt` ; `src/main.cpp`, entre `glfwInit` et la boucle.
- **Quoi :** un contexte 4.6 core courant, toutes les fonctions GL chargées, version et GPU affichés.
- **Pourquoi :** c'est le cœur de la tâche (relis *Contexte OpenGL et loader de fonctions*). Tout le projet repose
  sur ce contrat : un contexte courant, et des fonctions chargées.

**Fais ceci :**
1. Va sur `https://gen.glad.sh/` → *Generator* : **C/C++** ; *APIs* : **gl**, version **4.6**, profil **core** ;
   aucune extension ; aucune option (surtout pas *loader* : c'est GLFW qui fournira la fonction de chargement).
   *Generate* → télécharge le zip.
2. Décompresse-le dans `external/glad/` pour obtenir `external/glad/include/glad/gl.h`,
   `external/glad/include/KHR/khrplatform.h` et `external/glad/src/gl.c`.
3. Ajoute un `external/glad/README.md` d'une ligne avec ces paramètres, pour pouvoir régénérer à l'identique.

**Référence à ajouter au `CMakeLists.txt` :**
```cmake
# glad : une petite bibliothèque statique compilée à partir du .c généré.
add_library(glad STATIC external/glad/src/gl.c)
# PUBLIC = ce dossier d'include sert à glad ET à quiconque linke glad (notre exe).
target_include_directories(glad PUBLIC external/glad/include)

# Remplace le target_link_libraries de l'étape 2 :
target_link_libraries(stylized-renderer PRIVATE glfw glad)
```

**Séquence d'appels — l'ordre est le contenu de l'étape :**
1. Includes : `#include <glad/gl.h>` (puis GLFW, avec `GLFW_INCLUDE_NONE` toujours défini).
2. Après `glfwInit`, **avant** `glfwCreateWindow`, les *hints* (ils décrivent la *prochaine* fenêtre créée) :
   `glfwWindowHint(GLFW_CONTEXT_VERSION_MAJOR, 4)`, `glfwWindowHint(GLFW_CONTEXT_VERSION_MINOR, 6)`,
   `glfwWindowHint(GLFW_OPENGL_PROFILE, GLFW_OPENGL_CORE_PROFILE)`.
3. `glfwCreateWindow(...)` (déjà fait) : la fenêtre **et son contexte** existent.
4. `glfwMakeContextCurrent(window)` : à partir d'ici, les appels GL de ce thread visent ce contexte.
5. `int version = gladLoadGL(glfwGetProcAddress);` : glad demande au driver, via GLFW, l'adresse de chaque
   fonction GL. Il retourne la version chargée, ou **0 en cas d'échec** → message, nettoyage, `return 1`.
   Avec glad 2, `GLAD_VERSION_MAJOR(version)` et `GLAD_VERSION_MINOR(version)` décodent ce nombre.
6. Vérification auprès du driver : `glGetString(GL_VERSION)` et `glGetString(GL_RENDERER)`. Ils retournent un
   `const GLubyte*` : caste-le en `const char*` pour l'afficher.

Pour bien voir pourquoi l'ordre compte, fais l'expérience : appelle `glClearColor` **avant** le point 5 et lance en
Debug. Tu obtiens une *access violation* sur l'adresse `0x0`. Dans le debugger, regarde la valeur de
`glad_glClearColor` : c'est le pointeur que glad n'a pas encore rempli. Remets ensuite l'ordre correct.

- **Attention :** les exemples de LearnOpenGL utilisent **glad 1** (`glad/glad.h`, `gladLoadGLLoader`). Ne les copie pas tels quels.
- **Résultat intermédiaire :** le terminal affiche `OpenGL 4.6.0 NVIDIA …` et `NVIDIA GeForce RTX 4060 …`.
  Si un autre GPU apparaît (un iGPU), signale-le au debrief. **Commit.**

<details><summary>Si tu bloques — squelette</summary>

```
#include <glad/gl.h>
#define GLFW_INCLUDE_NONE
#include <GLFW/glfw3.h>

main:
    ... callback, glfwInit ...
    glfwWindowHint x3 (4, 6, core)
    window = glfwCreateWindow(...)  (+ test nullptr)
    glfwMakeContextCurrent(window)
    version = gladLoadGL(glfwGetProcAddress)
    si version == 0 → stderr, glfwDestroyWindow, glfwTerminate, return 1
    printf("OpenGL %s\n%s\n", (const char*)glGetString(GL_VERSION), (const char*)glGetString(GL_RENDERER))
    ... boucle de l'étape 2 ...
```
</details>

### Étape 4 — Boucle de rendu : effacer en couleur, swap, v-sync, Échap
- **Où :** `src/main.cpp` : juste après le chargement de glad, et dans la boucle.
- **Quoi :** une fenêtre remplie de ta couleur à chaque frame, synchronisée sur l'écran, qui se ferme avec Échap.
- **Pourquoi :** c'est la boucle qui accueillera tout le rendu du projet ; elle doit être juste dès maintenant.

**Séquence d'appels :**
1. Avant la boucle : `glfwSwapInterval(1)` (v-sync). Ça s'applique au contexte **courant**, donc après `glfwMakeContextCurrent`.
2. Dans la boucle, dans cet ordre :
   - `glfwPollEvents()` ;
   - si `glfwGetKey(window, GLFW_KEY_ESCAPE) == GLFW_PRESS` → `glfwSetWindowShouldClose(window, GLFW_TRUE)` ;
   - `glClearColor(r, g, b, 1.0f)` : **règle** la couleur, un état du contexte (floats entre 0 et 1) ;
   - `glClear(GL_COLOR_BUFFER_BIT)` : **remplit** le back buffer avec cette couleur ;
   - `glfwSwapBuffers(window)` : affiche le back buffer. Sans swap, rien n'apparaît jamais.

- **À observer :** `glClearColor` pourrait être appelé une seule fois avant la boucle, puisque c'est un état qui
  persiste. Essaie, et vérifie que le rendu est identique. Ouvre aussi le Gestionnaire des tâches, onglet GPU :
  avec `glfwSwapInterval(0)`, l'usage grimpe ; avec `1`, il reste bas.
- **Résultat final :** une fenêtre de ta couleur ; changer la couleur dans le code puis relancer change le rendu ;
  Échap ou la croix ferment proprement. **Commit.**

## Vérification
- **Depuis VS Code :** ouvre le dossier du repo → **CMake: Select Configure Preset** → `x64-debug` → **CMake: Build**
  (`F7`) → **CMake: Run Without Debugging** (ou **CMake: Debug** : CMake Tools utilise alors le débogueur MSVC
  `cppvsdbg`, le même moteur que celui de l'IDE Visual Studio).
- **Depuis un terminal** (Developer PowerShell for VS 2026, **pas** le terminal intégré de VS Code ; vérifie
  avec `Get-Command cmake` qu'il est sous `Microsoft Visual Studio\18\...`) :
  `cmake --preset x64-debug` puis `cmake --build --preset x64-debug`.
- **Test de reproductibilité :** supprime `out/`, reconfigure, rebuild : ça doit marcher sans intervention
  (GLFW est re-téléchargé, glad est dans le repo).
- **Ce que tu dois observer :**
  - dans *Output › CMake/Build* : le `cmake.exe` de Visual Studio (pas `msys64`), `The C compiler identification is MSVC …`
    **et** `The CXX compiler identification is MSVC …` ;
  - dans `out/build/x64-debug/CMakeCache.txt` : `CMAKE_CXX_COMPILER` pointe vers `…\VC\Tools\MSVC\…\cl.exe`.
    Regarde aussi `CMAKE_MAKE_PROGRAM` (le `ninja.exe` utilisé) : celui de VS est préférable, mais celui de MSYS2
    marcherait aussi, car Ninja ne fait qu'orchestrer les appels à `cl` ;
  - dans le terminal de l'exe : une version `4.6…` et le renderer `NVIDIA GeForce RTX 4060…` ;
  - une fenêtre de ta couleur ; Échap la ferme ; code de sortie 0 ;
  - `git status` ne montre ni `out/` ni `.vscode/`.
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
- **Configuration de CMake Tools :** (A) `CMakePresets.json` ; (B) *kits* CMake Tools (« Visual Studio Community 2026 - amd64 »).
  *Recommandé : A* : c'est le format standard de CMake, il marche aussi en ligne de commande et dans n'importe quel
  éditeur, et il fige le compilateur `cl` dans le repo. Les kits sont propres à CMake Tools et vivent hors du repo.
- **Comment forcer le bon `cmake` :** (A) `cmake.cmakePath` dans les réglages **utilisateur** VS Code ; (B) le même
  réglage dans `.vscode/settings.json` du repo ; (C) retirer `C:\msys64\mingw64\bin` du PATH système.
  *Recommandé : A.* C'est local à ta machine et sans effet de bord. B mettrait un chemin propre à ta machine dans le repo.
  C est plus propre à long terme, mais touche tous tes autres usages de MSYS2 : à toi de voir.
- **Ton `cmake_minimum_required(VERSION 4.2.3)` :** le garder, c'est un garde-fou (le CMake 3.31 de MSYS2 est refusé
  net, avec un message clair) ; le baisser (ex. 3.24), c'est accepter n'importe quel CMake récent. *Recommandé : le
  garder tant que tu es seul sur le projet*, mais en sachant pourquoi.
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
- Un `.vscode/launch.json` (type `cppvsdbg`, `program` = `${command:cmake.launchTargetPath}`) pour lancer le
  débogueur avec `F5`, et définir le dossier de travail (`cwd`) : ça deviendra utile quand l'exe lira `shaders/`.
- Une petite structure RAII qui appelle `glfwTerminate` dans son destructeur, pour ne plus avoir à le faire à chaque `return` d'erreur.

<!-- La section « ## Debrief » est ajoutée ici par /debrief. -->

## Debrief — 2026-12-01

**Verdict : terminé.**

**Vérification**
- Configure + build depuis zéro (dossier temporaire, CMake de VS 2026 + `vcvars64`) : GLFW 3.4 re-téléchargé, 30/30 étapes, exit 0. Le test de reproductibilité passe.
- `CMakeCache.txt` : `CMAKE_C/CXX_COMPILER` = `…\VC\Tools\MSVC\14.51.36231\…\cl.exe` ; `CMAKE_COMMAND` du `out/` de l'utilisateur = le `cmake.exe` de VS (donc `cmake.cmakePath` est bien réglé). `CMAKE_MAKE_PROGRAM` = le Ninja de MSYS2 (acceptable).
- `cmake_minimum_required(VERSION 4.2)` a refusé le CMake 3.31 de MSYS2 lors d'un essai : le garde-fou fonctionne.
- glad 2.0.8, `gl:core=4.6`, `LOADER = False`, README de régénération présent.
- `out/` et `.vscode/` ignorés par git.
- Non confirmé : la sortie `GL_VERSION` / `GL_RENDERER` (RTX 4060 attendu) et l'expérience `glClearColor` avant `gladLoadGL`.

**Remarques**
- Réussi : bonus RAII fait (`GlfwContext` avec `Library` + `unique_ptr<GLFWwindow, WindowDeleter>`) avec le bon ordre des membres (bibliothèque construite en premier, détruite en dernier) ; séquence hints → create → make current → `gladLoadGL` → swap interval respectée ; CMake par targets, sans glob ni standard global ; `launch.json` ajouté.
- Bug corrigé pendant le debrief : le constructeur ignorait `width`/`height`/`title` (oubli lors du refactor).
- `_NODISCARD` (macro interne à la STL de MSVC, identifiant réservé) : elle s'expand bien en `[[nodiscard]]`. L'utilisateur l'a choisie parce que le language server signale une erreur sur `[[nodiscard]]` écrit en clair, alors que le build en `-std:c++20` passe. C'est le symptôme d'un IntelliSense qui n'utilise pas la config de CMake Tools (aucun `C_Cpp.default.configurationProvider` réglé). À diagnostiquer avec *C/C++: Log Diagnostics*.
- À anticiper : `GlfwContext` mélange bibliothèque (process-wide), fenêtre et chargement GL : deux instances → `glfwTerminate` prématuré. `launch.json` `cwd: ${fileDirname}` posera problème à la tâche 3 (chemins `shaders/`).

**Check de compréhension**
1. glad après le contexte courant : juste sur le *quoi*. Complété sur le *pourquoi* : `wglGetProcAddress` répond pour le contexte courant ; sans contexte → `NULL` partout.
2. `PUBLIC` vs `PRIVATE` : idée juste, mais imprécise sur l'endroit qui casse. Ce sont les consommateurs (`stylized-renderer`) qui perdent l'include, pas glad elle-même.
3. FetchContent : lieu juste (`_deps/glfw-src`). Le moment était inexact : le téléchargement se fait au **configure**, la compilation au **build**.

**À retenir** : configure ≠ build ; la propagation des usage requirements (`PUBLIC`/`PRIVATE`/`INTERFACE`) ; le loader GL dépend du contexte courant.
