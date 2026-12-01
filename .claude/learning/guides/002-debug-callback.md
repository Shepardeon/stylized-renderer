---
id: 002
title: Contexte debug + glDebugMessageCallback, erreur GL provoquée
milestone: 1
status: terminé         # en-cours | terminé | abandonné
created: 2026-12-01
base_commit: 86aec975714b21e78a4d8548b7ea37382b20675c
---

# Guide 002 — Contexte debug + `glDebugMessageCallback`, erreur GL provoquée

## TL;DR
Aujourd'hui, une erreur OpenGL ne laisse aucune trace : l'appel fautif est ignoré et le rendu est simplement faux (ou noir).
Après cette tâche, le driver t'**appelle** dès qu'un appel GL est invalide, avec un message lisible dans la console.
En Debug, un breakpoint posé dans ce callback t'arrête sur la ligne fautive.
L'approche : demander un **contexte debug** à GLFW, puis installer un callback dans un petit module `GlDebug` séparé de `GlfwContext`.

**Dedans :** hint de contexte debug, vérification du flag, callback, filtrage, mise en forme des messages, deux erreurs provoquées exprès.
**Dehors :** le triangle (tâche suivante), le `cwd` de `launch.json`, le redécoupage de `GlfwContext`.

## Ce que tu vas apprendre
- Comment OpenGL signale (ou ne signale pas) une erreur : `glGetError` contre le **debug output** (core depuis 4.3).
- Ce qu'est un contexte debug, et pourquoi le debug output est un **état du contexte**, au même titre que la couleur de clear.
- Brancher un callback C appelé par le driver depuis du C++ : signature, convention d'appel, `userParam`, pas d'exception, synchrone ou asynchrone.

## Concepts clés

### Comment OpenGL signale une erreur
Un appel GL invalide (enum inconnu, objet inexistant, mauvais état) **ne plante pas et ne renvoie rien**.
Le driver ignore l'appel et lève un *flag d'erreur* dans le contexte. Il y a deux façons de le savoir :

1. **`glGetError()`**, l'ancienne méthode. Elle renvoie *un* code (`GL_INVALID_ENUM`, `GL_INVALID_OPERATION`, `GL_INVALID_VALUE`…)
   et remet ce flag à zéro. Il faut l'appeler toi-même, après coup, et en boucle tant qu'elle ne renvoie pas `GL_NO_ERROR`.
   Tu sais *qu'il y a eu* une erreur depuis le dernier appel, mais pas *où*, ni *pourquoi*.
2. **Le debug output** (extension `KHR_debug`, intégrée au core en 4.3, donc dispo chez toi en 4.6). Le driver appelle
   **ta** fonction à chaque événement, avec :
   - une **source** : API, compilateur de shaders, système de fenêtrage, application… ;
   - un **type** : erreur, comportement déprécié ou indéfini, performance, portabilité… ;
   - une **sévérité** : high, medium, low ou notification ;
   - un **id** et un **message texte écrit par le driver**. Celui de NVIDIA est souvent explicite.

   Le debug output ne remonte pas que les erreurs. Il remonte aussi des avertissements de performance et des
   notifications. NVIDIA, par exemple, envoie beaucoup de notifications sur l'emplacement des buffers en mémoire
   (« … will use VIDEO memory … »). Tu en verras dès le triangle, d'où le filtrage de l'étape 3.

L'erreur classique, c'est de ne rien brancher du tout. Au premier écran noir du triangle, on cherche alors
pendant une heure une faute que le driver aurait décrite en une phrase.

*Pour creuser :* OpenGL Wiki (khronos.org/opengl/wiki), pages « OpenGL Error » et « Debug Output » ; spécification
OpenGL 4.6 Core, chapitre 20 « Debug Output » ; LearnOpenGL, chapitre « In Practice › Debugging », section *Debug output*.
Ce chapitre utilise glad 1, mais les appels GL sont identiques.

### Contexte debug et `GL_DEBUG_OUTPUT` : un état du contexte
Rappel du guide 001 : tout l'état OpenGL vit dans le **contexte courant**. Le debug output ne fait pas exception :
- **Le contexte debug** se demande **à la création** du contexte, par un hint GLFW. On ne peut pas le rajouter
  après coup. Dans un contexte debug, le driver fait plus de vérifications et produit des messages plus détaillés,
  pour un coût en performance (d'où l'idée de le réserver au build Debug).
- **`GL_DEBUG_OUTPUT`** est un interrupteur `glEnable`/`glDisable` du contexte. Il est activé par défaut dans un
  contexte debug et désactivé sinon. L'activer explicitement documente ton intention et ne coûte rien.
- **Le callback** est enregistré dans le contexte **courant** par `glDebugMessageCallback`. C'est le même
  mécanisme que pour glad : un appel GL vise le contexte courant. Il faut donc l'installer **après**
  `glfwMakeContextCurrent` et `gladLoadGL`. Avant, le pointeur `glad_glDebugMessageCallback` vaut `nullptr` :
  c'est le crash que tu as provoqué au guide 001.

Pour vérifier qu'on a bien obtenu un contexte debug, on demande au contexte ses flags
(`GL_CONTEXT_FLAGS`) et on teste le bit `GL_CONTEXT_FLAG_DEBUG_BIT`. Un hint n'est qu'une *demande* : on vérifie toujours le résultat.

*Pour creuser :* doc GLFW, « Window guide › Window creation hints », hint `GLFW_CONTEXT_DEBUG`.
`GLFW_OPENGL_DEBUG_CONTEXT`, le nom utilisé par LearnOpenGL, en est un alias dans GLFW 3.4.

### Un callback C appelé par le driver, depuis du C++ ⭐
Le driver est du code C (dans `nvoglv64.dll`), et il appelle ta fonction à travers un pointeur. D'où quatre contraintes :

1. **Signature exacte.** glad la définit dans `external/glad/include/glad/gl.h` (ligne ~1603) :
   ```c
   typedef void (GLAD_API_PTR *GLDEBUGPROC)(GLenum source, GLenum type, GLuint id, GLenum severity,
                                            GLsizei length, const GLchar *message, const void *userParam);
   ```
   `GLAD_API_PTR` vaut `APIENTRY`, c'est-à-dire `__stdcall` sous Windows (`gl.h` lignes ~147–149). C'est la
   **convention d'appel**, la façon dont arguments et pile sont gérés. En x64, MSVC l'ignore et tout marche même
   sans. En x86, une fonction déclarée sans `GLAD_API_PTR` **ne compile pas** comme `GLDEBUGPROC`. Mets-le quand
   même, entre le type de retour et le nom : c'est le contrat de l'API.
2. **`userParam`** est un `const void*` que tu passes à l'installation et que le driver te rend tel quel à chaque
   appel. C'est le moyen standard en C de donner un contexte à un callback (un logger, un objet…). On n'en a pas
   besoin ici : passe `nullptr`.
3. **Aucune exception ne doit sortir du callback.** Une exception C++ qui traverse des frames C du driver a un
   comportement **indéfini**. Marque le callback `noexcept` : si quelque chose lance, le programme s'arrête net avec
   `std::terminate` au lieu de corrompre la pile en silence. Si tu veux réagir fortement à une erreur, fais-le
   *dans* le callback (log, voire breakpoint), pas en lançant une exception.
4. **Synchrone ou asynchrone.** Par défaut, le driver peut appeler le callback **plus tard, depuis un autre
   thread**. La pile d'appels ne contient alors plus ta ligne fautive, et deux messages peuvent s'entremêler dans
   `std::cerr`. `glEnable(GL_DEBUG_OUTPUT_SYNCHRONOUS)` force l'appel **pendant** l'appel GL fautif, sur ton thread.
   C'est un peu plus lent, mais c'est ce qui rend le breakpoint utile.

*Pour creuser :* page de référence `glDebugMessageCallback` (registre Khronos des man pages OpenGL 4, ou docs.gl) ;
OpenGL Wiki « Debug Output », sections *Message Components* et *Getting messages*.

## Modèle mental

État actuel :
```
main()                                   src/main.cpp
 └─ GlfwContext context(1280, 720, ...)  src/GlfwContext.cpp, constructeur (lignes ~32–52)
      ├─ Library : glfwSetErrorCallback + glfwInit
      ├─ glfwWindowHint ×3 (4, 6, core)      ← le hint « debug » va ici (étape 1)
      ├─ glfwCreateWindow / MakeContextCurrent
      ├─ gladLoadGL(glfwGetProcAddress)
      └─ glfwSwapInterval(1)
 ├─ glGetString(GL_VERSION / GL_RENDERER)
 │                                       ← EnableGlDebugOutput() va ici (étape 2), avant tout autre appel GL
 └─ boucle : poll, Échap, clear, swap
```

Structure cible : un petit module **`src/GlDebug.h` / `src/GlDebug.cpp`** qui expose une seule fonction libre.
Le callback reste invisible, dans un namespace anonyme du `.cpp`, comme `OnGlfwError` dans `GlfwContext.cpp`.

Pourquoi pas dans `GlfwContext` ? Ta revue a noté que `GlfwContext` mélange déjà trois choses : la bibliothèque, la
fenêtre et le chargement GL. Le debug output relève d'OpenGL, pas de GLFW. Il ne restera dans `GlfwContext` que
**ce qui ne peut pas être ailleurs** : le hint, puisqu'il faut le poser avant `glfwCreateWindow`.

Conventions à imiter : PascalCase pour les fonctions (`PollEvents`, `OnGlfwError`), messages sur `std::cerr` préfixés
par la source (`[GLFW…]` → `[GL …]`), et `#include <glad/gl.h>` dans le `.cpp`, pas dans le header.

⚠️ `CMakeLists.txt` liste les sources **explicitement** dans `add_executable` (ligne ~23). Un nouveau `.cpp` non
ajouté donne un `LNK2019 unresolved external symbol` sur ta fonction, pas une erreur de compilation.

## Plan

> **Niveau de guidage : direct.** Ce guide donne la séquence exacte des appels GL. Tu écris le C++. Le
> pseudo-code reste replié, pour le cas où tu bloques.

### Étape 1 — Demander un contexte debug et le vérifier
- **Où :** `src/GlfwContext.cpp` → constructeur `GlfwContext::GlfwContext`, après les trois `glfwWindowHint`
  (lignes ~34–36). Pour l'affichage : `src/main.cpp`, après le `std::cout` de `GL_VERSION` / `GL_RENDERER` (lignes ~13–14).
- **Quoi :** passer d'un contexte 4.6 core « normal » à un contexte 4.6 core **debug** en build Debug, et l'afficher.
- **Pourquoi :** sans contexte debug, le driver peut produire moins de messages, voire aucun. Et un hint n'est
  qu'une demande, donc on vérifie ce qu'on a obtenu.

**Séquence :**
1. Dans le constructeur, avec les autres hints : `glfwWindowHint(GLFW_CONTEXT_DEBUG, GLFW_TRUE)`, entouré de
   `#ifndef NDEBUG` … `#endif`. CMake ajoute `/DNDEBUG` en Release, RelWithDebInfo et MinSizeRel, mais pas en Debug
   (c'est visible dans ton `CMakeCache.txt`, variables `CMAKE_CXX_FLAGS_*`).
2. Dans `main`, après l'affichage de la version : `GLint flags = 0; glGetIntegerv(GL_CONTEXT_FLAGS, &flags);`, puis
   affiche si `(flags & GL_CONTEXT_FLAG_DEBUG_BIT) != 0`.

- **Attention :** ton seul preset est `x64-debug`, donc le `#ifndef NDEBUG` est toujours vrai pour l'instant. Ce
  n'est pas un bug : c'est un préparatif pour le jour où tu ajouteras un preset Release.
- **Résultat intermédiaire :** la console affiche une ligne du genre `Debug context: yes`. Commente le hint,
  relance : `no`. Remets-le. **Commit.**

<details><summary>Si tu bloques — pseudo-code</summary>

```
// GlfwContext.cpp, constructeur
hints version 4 / 6 / core (déjà là)
#ifndef NDEBUG
    hint GLFW_CONTEXT_DEBUG = GLFW_TRUE
#endif
glfwCreateWindow ...

// main.cpp
flags = 0
glGetIntegerv(GL_CONTEXT_FLAGS, &flags)
cout << "Debug context: " << (flags & GL_CONTEXT_FLAG_DEBUG_BIT ? "yes" : "no")
```
</details>

### Étape 2 — Installer le callback et le tester avec un message maison ⭐ étape porteuse
- **Où :** à créer : `src/GlDebug.h` et `src/GlDebug.cpp`. À modifier : `CMakeLists.txt` → `add_executable`
  (ligne ~23), et `src/main.cpp` → juste après la construction de `GlfwContext` (ligne ~11).
- **Quoi :** un callback minimal qui affiche le message brut, installé par une fonction `EnableGlDebugOutput()`.
- **Pourquoi :** c'est le cœur de la tâche (relis *Un callback C appelé par le driver*). On vérifie d'abord que la
  plomberie marche, avant de soigner l'affichage (étape 3) ou de casser quoi que ce soit (étape 4).

**Header :** une seule déclaration, `void EnableGlDebugOutput();`, et aucun include GL. Le header n'a besoin
d'aucun type GL, et `main.cpp` inclut déjà glad.

**Dans `GlDebug.cpp` :**
1. `#include <glad/gl.h>`, `<iostream>`, puis un namespace anonyme contenant le callback :
   - retour `void`, puis `GLAD_API_PTR`, puis le nom ; les **7 paramètres** de `GLDEBUGPROC` dans l'ordre (voir
     *Concepts clés*) ; `noexcept` ;
   - corps minimal : `std::cerr << "[GL] " << message << "\n";`.
2. `EnableGlDebugOutput()`, **dans cet ordre** :
   1. lire `GL_CONTEXT_FLAGS` (comme à l'étape 1). Si le bit debug est absent, affiche-le et `return`. Pas de
      contexte debug signifie pas de messages fiables, donc on ne prétend pas le contraire ;
   2. `glEnable(GL_DEBUG_OUTPUT)` ;
   3. `glEnable(GL_DEBUG_OUTPUT_SYNCHRONOUS)` ;
   4. `glDebugMessageCallback(TonCallback, nullptr)`. Le second argument est le `userParam` ;
   5. message de test, envoyé par **toi** au système de debug :
      `glDebugMessageInsert(GL_DEBUG_SOURCE_APPLICATION, GL_DEBUG_TYPE_MARKER, 0, GL_DEBUG_SEVERITY_NOTIFICATION, -1, "Debug output enabled")`.
      `-1` = « chaîne terminée par `\0`, calcule la longueur ». Seules les sources `APPLICATION` et `THIRD_PARTY` sont autorisées ici.
3. Ajoute `src/GlDebug.cpp src/GlDebug.h` dans `add_executable`, puis appelle `EnableGlDebugOutput()` dans `main`
   **juste après** `GlfwContext context(...)`, pour que tous les appels GL suivants soient couverts. Le
   `glGetIntegerv` de l'étape 1 fait doublon avec celui de la fonction : tu peux retirer celui de `main`, ou garder
   l'affichage dans `EnableGlDebugOutput`.

- **Attention :**
  - si tu as filtré les notifications trop tôt (étape 3), le message de test n'apparaît plus. C'est normal, c'est sa sévérité ;
  - `LNK2019` sur `EnableGlDebugOutput` signifie que le `.cpp` n'est pas dans `add_executable` ;
  - `cannot convert … to 'GLDEBUGPROC'` signifie que la signature ne colle pas : vérifie l'ordre et les types des paramètres, et le `const` sur `message` et `userParam`.
- **Résultat intermédiaire :** au lancement, `[GL] Debug output enabled` dans la console, avant la boucle. **Commit.**

<details><summary>Indice 1 — piste</summary>

Le modèle à imiter est dans ton propre code : `OnGlfwError` dans `GlfwContext.cpp`, une fonction libre dans un
namespace anonyme passée par pointeur à une API C. Seules la signature et la convention d'appel changent.
</details>
<details><summary>Indice 2 — plus précis</summary>

La forme d'une déclaration avec convention d'appel : `void GLAD_API_PTR Nom(GLenum source, …) noexcept`.
`GLAD_API_PTR` se place entre le type de retour et le nom, comme `__stdcall` dans les en-têtes Win32.
</details>
<details><summary>Indice 3 — pseudo-code</summary>

```
namespace {
    void GLAD_API_PTR OnGlDebugMessage(source, type, id, severity, length, message, userParam) noexcept
        cerr << "[GL] " << message << "\n"
}

void EnableGlDebugOutput()
    flags = glGetIntegerv(GL_CONTEXT_FLAGS)
    si pas (flags & GL_CONTEXT_FLAG_DEBUG_BIT) → cerr "no debug context, GL debug output disabled"; return
    glEnable(GL_DEBUG_OUTPUT)
    glEnable(GL_DEBUG_OUTPUT_SYNCHRONOUS)
    glDebugMessageCallback(OnGlDebugMessage, nullptr)
    glDebugMessageInsert(APPLICATION, MARKER, 0, NOTIFICATION, -1, "Debug output enabled")
```
</details>

### Étape 3 — Rendre les messages lisibles et filtrer le bruit
- **Où :** `src/GlDebug.cpp` : le callback, plus de petites fonctions de traduction dans le namespace anonyme ;
  `EnableGlDebugOutput()`, juste après `glDebugMessageCallback`.
- **Quoi :** passer de `[GL] <message brut>` à une ligne du genre
  `[GL ERROR | API | HIGH | id 1282] <message>`. Les notifications sont filtrées, sauf celles que l'application envoie elle-même.
- **Pourquoi :** au triangle, puis au post-process, tu recevras des dizaines de messages. Sans la sévérité et le
  type, impossible de trier, et le bruit noie les vraies erreurs.

**Ce qu'il faut traduire en texte** (un `switch` par catégorie, avec un `default` qui renvoie `"?"`) :

| Paramètre | Valeurs `GL_DEBUG_…` |
|---|---|
| `source` | `SOURCE_API`, `SOURCE_WINDOW_SYSTEM`, `SOURCE_SHADER_COMPILER`, `SOURCE_THIRD_PARTY`, `SOURCE_APPLICATION`, `SOURCE_OTHER` |
| `type` | `TYPE_ERROR`, `TYPE_DEPRECATED_BEHAVIOR`, `TYPE_UNDEFINED_BEHAVIOR`, `TYPE_PORTABILITY`, `TYPE_PERFORMANCE`, `TYPE_MARKER`, `TYPE_PUSH_GROUP`, `TYPE_POP_GROUP`, `TYPE_OTHER` |
| `severity` | `SEVERITY_HIGH`, `SEVERITY_MEDIUM`, `SEVERITY_LOW`, `SEVERITY_NOTIFICATION` |

**Filtrage :** `glDebugMessageControl(source, type, severity, count, ids, enabled)` active ou coupe des familles de
messages. `GL_DONT_CARE` sert de joker. Les appels s'appliquent **dans l'ordre**, et le dernier qui touche un message gagne :
1. couper toutes les notifications : `glDebugMessageControl(GL_DONT_CARE, GL_DONT_CARE, GL_DEBUG_SEVERITY_NOTIFICATION, 0, nullptr, GL_FALSE)` ;
2. puis réactiver celles de **ta** source, pour que ton marqueur de l'étape 2 passe encore :
   même appel, avec `GL_DEBUG_SOURCE_APPLICATION` en source et `GL_TRUE`.

- **Attention :** le `glDebugMessageInsert` de l'étape 2 doit venir **après** le filtrage, sinon tu ne testes pas le filtre.
- **Résultat intermédiaire :** `[GL MARKER | APPLICATION | NOTIFICATION | id 0] Debug output enabled`. **Commit.**

<details><summary>Indice — forme d'une fonction de traduction</summary>

```
const char* SeverityToString(GLenum severity)
    switch severity
        GL_DEBUG_SEVERITY_HIGH → "HIGH"
        ...
        default → "?"
```
Une fonction par paramètre (`source`, `type`, `severity`), toutes `noexcept`, qui renvoient des littéraux : aucune
allocation, aucun risque d'exception dans le callback.
</details>

### Étape 4 — Casse-le exprès : provoquer des erreurs et remonter à la ligne fautive
- **Où :** `src/main.cpp`, juste après `EnableGlDebugOutput()` (temporaire, retiré à la fin).
- **Quoi :** voir deux vraies erreurs du driver, et utiliser le debugger pour remonter de l'erreur à la ligne qui l'a causée.
- **Pourquoi :** c'est la définition de « fini » du jalon 1 (« une erreur GL volontaire est remontée par le debug
  callback »), et le réflexe que tu utiliseras au triangle.

**Expériences, une par une :**
1. **`GL_INVALID_ENUM`** : `glEnable(GL_TRIANGLES)`. `GL_TRIANGLES` est un mode de dessin, pas une
   fonctionnalité activable. Lance et lis le message de NVIDIA.
2. **`GL_INVALID_OPERATION`** : `glBindBuffer(GL_ARRAY_BUFFER, 12345)`. En profil core, on ne peut lier que des
   noms de buffer **créés par GL**. Note la différence de type et de message avec le cas 1.
3. **Remonter à la ligne** : pose un breakpoint dans ton callback, puis lance avec le debugger (`F5`, ton
   `launch.json` `cppvsdbg`). Quand il s'arrête, ouvre la *Call Stack* de VS Code : sous ton callback, tu vois des
   frames du driver (`nvoglv64.dll`), puis **`main` à la ligne de l'appel fautif**. C'est grâce à `GL_DEBUG_OUTPUT_SYNCHRONOUS`.
4. **Retire le synchrone** (commente le `glEnable(GL_DEBUG_OUTPUT_SYNCHRONOUS)`) et refais le point 3. Selon ce que
   fait le driver, la pile peut ne plus contenir `main`, ou montrer un autre thread. Que le comportement change ou non,
   rappelle-toi la règle : **sans synchrone, aucune garantie**. Remets la ligne.
5. **Comparaison avec l'ancienne méthode** : désactive le callback (commente l'appel à `EnableGlDebugOutput()`),
   garde l'erreur 2, et ajoute juste après une boucle `while ((err = glGetError()) != GL_NO_ERROR)` qui affiche `err`
   en hexadécimal. Tu obtiens `0x502` (= `GL_INVALID_OPERATION`), et rien d'autre : ni message, ni contexte.
   Remets le callback.

- **Attention :** retire ensuite les erreurs volontaires et la boucle `glGetError`, ou isole-les derrière un flag (voir *Décisions ouvertes*).
  Si tu les oublies, le callback criera à chaque lancement.
- **Résultat final :** deux messages `ERROR | API | HIGH` distincts, et un arrêt du debugger qui pointe la ligne
  fautive dans `main`. Nettoyage fait, **commit**.

<details><summary>Si le callback ne se déclenche pas</summary>

Vérifie, dans l'ordre :
1. la ligne `Debug context: yes` ;
2. que l'erreur est provoquée **après** `EnableGlDebugOutput()` ;
3. que ton filtre ne coupe pas les sévérités `HIGH` ou `MEDIUM`. Une erreur d'API est en `HIGH` chez NVIDIA, mais
   ne présume pas, affiche-la ;
4. que tu ne lances pas un vieil exécutable (`F7` avant `F5`).
</details>

## Vérification
- **Build :** `CMake: Build` (`F7`) sans warning nouveau ; `CMake: Debug` / `F5`.
- **Ce que tu dois observer :**
  - `Debug context: yes`, puis la ligne de marqueur `[GL MARKER | APPLICATION | NOTIFICATION …] Debug output enabled` ;
  - avec les erreurs volontaires : deux lignes `ERROR`, l'une avec `GL_INVALID_ENUM`, l'autre avec
    `GL_INVALID_OPERATION` dans le texte du driver ;
  - au breakpoint : `main` et la ligne fautive dans la *Call Stack* ;
  - sans les erreurs volontaires : seule la ligne de marqueur, et la fenêtre cornflower blue comme avant.
- **La tâche est finie quand :** tout ce qui précède est vrai, que le code est nettoyé et commité, et que tu sais
  expliquer avec tes mots :
  1. pourquoi `glDebugMessageCallback` doit être appelé après `gladLoadGL`, et à quel objet le callback est attaché ;
  2. ce que `GL_DEBUG_OUTPUT_SYNCHRONOUS` change, et pourquoi c'est lui qui rend le breakpoint utile ;
  3. pourquoi le callback est `noexcept` et ce qui se passerait si une exception en sortait ;
  4. ce que `glGetError` ne peut pas te dire et que le callback te dit.

## Décisions ouvertes
- **Où vit le code du debug output :** (A) module `GlDebug` séparé, fonction libre appelée depuis `main` ; (B) dans
  le constructeur de `GlfwContext`, juste après `gladLoadGL`. *Recommandé : A.* Il répond directement au point de
  ta revue : `GlfwContext` mélange déjà trois responsabilités. Le debug output est de l'OpenGL, pas du GLFW. Coût :
  le hint (dans `GlfwContext`) et l'installation (dans `GlDebug`) sont à deux endroits. C'est inévitable, puisque le
  hint doit précéder la création de la fenêtre.
- **Contexte debug toujours, ou seulement en Debug :** (A) `#ifndef NDEBUG` ; (B) toujours. *Recommandé : A.* C'est
  la convention C/C++ habituelle, et un contexte debug peut coûter en performance. B se défend pour un projet
  d'apprentissage où tu veux les messages même en mesurant des performances. Mais au jalon 6, tu chronométreras le
  Kuwahara, et il vaudra mieux mesurer sans les vérifications du driver.
- **Filtrage des notifications :** (A) couper toutes les notifications sauf celles de `APPLICATION` ; (B) tout garder.
  *Recommandé : A*, sinon le bruit de NVIDIA arrive dès le premier buffer. Si un jour un message te manque, tu le
  réactiveras ponctuellement.
- **Erreurs volontaires après la tâche :** (A) les supprimer ; (B) les garder derrière une constante ou une touche
  pour rejouer le test. *Recommandé : A.* L'historique git garde la trace, et un test qui casse exprès n'a pas sa
  place dans la boucle de rendu.

## Pour aller plus loin (optionnel)
- **S'arrêter automatiquement sur une erreur :** en Debug, appelle `__debugbreak()` (intrinsèque MSVC) dans le callback
  quand `type == GL_DEBUG_TYPE_ERROR`. Le debugger s'arrête sur la ligne fautive sans breakpoint manuel. Pense à ce
  qui se passe si tu lances **sans** debugger, et décide si c'est acceptable.
- **Groupes de debug :** `glPushDebugGroup` / `glPopDebugGroup` encadrent une passe de rendu d'un nom. Ces noms
  apparaîtront dans RenderDoc (dernière tâche du jalon), et ce sera très utile au jalon 5 (multi-passes).
  `glObjectLabel` nomme un buffer ou un shader de la même façon.
- **Filtrer un id précis :** quand une notification NVIDIA récurrente apparaîtra au triangle, coupe-la par son
  **id** avec `glDebugMessageControl(…, count = 1, ids = &id, GL_FALSE)` plutôt que par sévérité.

<!-- La section « ## Debrief » est ajoutée ici par /debrief. -->

## Debrief — 2026-12-01

**Verdict : terminé avec réserves.**

**Vérification**
- Build MSVC Debug (dossier temporaire, `/W4`) : OK. Restent deux C4100 (`length`, `userParam` non utilisés) dans `GlDebug.cpp`.
- Exécution : `Debug output enabled` est reçu via le callback (le filtre laisse passer `APPLICATION`), `Debug context: yes`, `4.6.0 NVIDIA 617.42`, `NVIDIA GeForce RTX 4060` (GPU dédié confirmé, point laissé ouvert au guide 001).
- Étape 4 faite d'après l'utilisateur : erreurs provoquées, `main` présent dans la *Call Stack* en synchrone, absent sans. Messages exacts non rapportés.

**Remarques**
- Réussi : hint sous `#ifndef NDEBUG` avant `glfwCreateWindow`, `EnableGlDebugOutput()` appelé juste après le contexte ; filtrage dans le bon ordre et testé par le marqueur ; signature `GLAD_API_PTR`, namespace anonyme, header sans include GL ; module séparé de `GlfwContext`.
- Corrigé pendant le debrief : étiquette `GL ERROR` écrite en dur (un marqueur s'affichait comme une erreur) ; `noexcept` manquant ; `__debugbreak` placé avant l'affichage du message.
- Réserves :
  - `__debugbreak()` reste conditionné à `NDEBUG` seulement. Un exe Debug lancé **sans** debugger plante (exception breakpoint non gérée). Piste : `IsDebuggerPresent()` (Win32).
  - Corrections pas encore commitées au moment du debrief.
- Mineur : C4100 (`[[maybe_unused]]` ou paramètres non nommés) ; `switch` avec variable `result` plutôt que `return` direct ; `cout`/`cerr` mélangés ; flag de contexte lu deux fois ; pas de retour à la ligne en fin de fichier.

**Check de compréhension**
1. Après `gladLoadGL` : juste dans l'idée, imprécis dans le mécanisme. Le callback n'est pas « attaché dans un espace mémoire NULL ». Avant `gladLoadGL`, c'est le **pointeur de fonction** `glad_glDebugMessageCallback` qui vaut `nullptr`, et l'appel plante à l'adresse 0. Une fois chargé, le callback est enregistré comme **état du contexte courant** : un autre contexte ne l'aurait pas.
2. `noexcept` : juste. Nuance : le code peut toujours lancer une exception *à l'intérieur*. C'est la **sortie** de la fonction qui déclenche `std::terminate`, au lieu de dérouler la pile à travers les frames C du driver (comportement indéfini).
3. `glGetError` : juste (seulement un code d'erreur, sans sévérité, source ni message). À ajouter : il ne dit pas non plus **quel appel** a échoué, et il faut l'interroger soi-même après coup. Le callback synchrone, lui, arrive pendant l'appel fautif.

**À retenir** : le debug output est un état du contexte ; synchrone = pile exploitable ; `NDEBUG` (type de build) ≠ debugger attaché.
