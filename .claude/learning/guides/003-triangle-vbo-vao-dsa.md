---
id: 003
title: Triangle coloré — VBO + VAO en DSA, shaders lus depuis des fichiers
milestone: 1
status: terminé         # en-cours | terminé | abandonné
created: 2026-12-02
base_commit: aa8ebbfa897cf1464e04f6f36bcb8aef2ec69650
---

# Guide 003 — Triangle coloré : VBO + VAO en DSA, shaders lus depuis des fichiers

## TL;DR
Aujourd'hui, la fenêtre ne fait que s'effacer en cornflower blue. Après cette tâche, elle affiche un triangle dont
les trois sommets sont rouge, vert et bleu, avec un dégradé à l'intérieur. Les shaders GLSL sont lus depuis `shaders/`
au lancement : modifier le `.frag` puis relancer change le rendu, **sans recompiler**.
L'approche : un petit module `Shader` (lecture de fichier, compilation, link, logs d'erreur), puis un premier triangle
**sans buffer** pour valider les shaders seuls, et enfin les vrais sommets dans un VBO décrit par un VAO, en DSA.

**Dedans :** dossier `shaders/` et résolution de son chemin, compilation/link avec logs, VBO + VAO en DSA, attributs
position + couleur entrelacés, draw call, libération des objets GL.
**Dehors :** structure `Shader` RAII et hot-reload (jalon 2), uniforms (jalon 2), index buffer et matrices (jalon 3),
gestion du resize (jalon 3), RenderDoc (tâche suivante).

## Ce que tu vas apprendre
- Le trajet complet d'un sommet dans le pipeline minimal : octets dans un buffer → *vertex fetch* décrit par le VAO →
  vertex shader → rasterisation → **interpolation des varyings** → fragment shader → pixel.
- Le modèle de vertex specification moderne (GL 4.3+, utilisé en DSA) : **format** d'attribut, **binding point**, buffer.
  C'est ce qui sépare un VAO correct d'un écran vide sans aucune erreur.
- Construire un shader program et diagnostiquer ses erreurs : compilation, link, info log. Et savoir où l'exe cherche ses fichiers.

## Concepts clés

### Le pipeline minimal, sommet par sommet
Le triangle traverse ces étapes. Celles en **gras** sont programmables (ou configurées) par toi aujourd'hui :

```
VBO (octets en VRAM)
  │  **vertex fetch** : le VAO dit comment découper les octets en attributs
  ▼
**vertex shader** (1 exécution par sommet) → écrit gl_Position (clip space) + des « varyings » (ex. couleur)
  ▼
clipping, division par w → NDC, viewport → coordonnées pixel      (fixe)
  ▼
rasterisation : quels pixels couvre le triangle ?                  (fixe)
  │  interpolation des varyings pour chaque pixel couvert
  ▼
**fragment shader** (1 exécution par pixel couvert) → couleur de sortie
  ▼
framebuffer (la fenêtre), puis glfwSwapBuffers
```

Deux points que ton profil signale comme à consolider :

1. **Ce que sort le vertex shader.** `gl_Position` est un `vec4` en **clip space** `(x, y, z, w)`. Le GPU garde ce qui
   vérifie `-w ≤ x, y, z ≤ w`, puis divise par `w` pour obtenir les **NDC** (*normalized device coordinates*), un cube
   `[-1, 1]³`. Aujourd'hui tu écris `w = 1` : tes positions *sont* donc déjà des NDC. `(0, 0)` est le centre de la
   fenêtre, `x = 1` le bord droit, `y = 1` le bord **haut** (y vers le haut, contrairement aux coordonnées écran).
   Le jalon 3 rendra `w` intéressant (perspective). Pour l'instant, retiens que tout ce qui sort de `[-1, 1]` est coupé.
2. **L'interpolation des varyings.** Le vertex shader ne tourne que 3 fois, mais le fragment shader tourne pour chaque
   pixel du triangle, donc des milliers de fois. Les valeurs écrites dans les variables `out` du vertex shader sont
   **interpolées** entre les trois sommets (pondération barycentrique : plus un pixel est près d'un sommet, plus il en
   prend la valeur), puis livrées dans les `in` du fragment shader. Trois couleurs en entrée donnent donc un dégradé.
   Le qualificatif `flat` désactive l'interpolation (expérience à l'étape 5).

L'erreur classique, c'est de penser que le fragment shader « connaît » le triangle. Il ne voit qu'un pixel et les
valeurs interpolées pour lui. Rien d'autre.

*Pour creuser :* OpenGL Wiki (khronos.org/opengl/wiki), pages « Rendering Pipeline Overview », « Vertex Post-Processing »
et « Fragment Shader » ; LearnOpenGL, « Getting started › Hello Triangle » (version non-DSA, mais le pipeline est le même).

### Buffers en DSA : `glCreate*` et stockage immuable
**DSA** (*Direct State Access*, core en 4.5) veut dire qu'on modifie un objet **en passant son nom** en argument,
au lieu de le lier (*bind*) à un point du contexte puis de modifier « ce qui est lié ». Comparaison :

| Ancien style (LearnOpenGL) | DSA |
|---|---|
| `glGenBuffers` → `glBindBuffer(GL_ARRAY_BUFFER, vbo)` → `glBufferData(GL_ARRAY_BUFFER, …)` | `glCreateBuffers` → `glNamedBufferStorage(vbo, …)` |
| modifie l'objet lié au point `GL_ARRAY_BUFFER` : effet de bord sur l'état global | modifie `vbo`, et rien d'autre |

Deux détails qui comptent :
- **`glCreateBuffers` crée l'objet**, alors que `glGenBuffers` ne fait que *réserver un nom*, qui ne devient un objet
  qu'au premier bind. Tu as touché ça au guide 002 : `glBindBuffer(…, 12345)` échouait parce que 12345 n'avait jamais
  été créé. En DSA, un nom venu de `glGen*` et jamais lié n'est **pas** un objet valide. Utilise toujours `glCreate*`.
- **`glNamedBufferStorage` alloue un stockage immuable** : taille fixée une fois pour toutes, données copiées depuis
  ton pointeur CPU. Le dernier argument (`flags`) dit ce que le CPU aura le droit de faire ensuite. `0` signifie
  « rien : données statiques, écrites une fois ». C'est exactement ton triangle, et c'est le cas le plus simple à
  optimiser pour le driver. La taille est en **octets** (`sizeof` du tableau, pas le nombre de sommets).

*Pour creuser :* OpenGL Wiki, pages « Buffer Object » (section *Immutable Storage*) et « Direct State Access » ;
spécification OpenGL 4.6 Core, chapitre 6 « Buffer Objects ».

### Le VAO : format, binding point, buffer ⭐
Un VBO n'est qu'une suite d'octets : il ne sait pas qu'il contient des sommets. Le **VAO** (*vertex array object*)
décrit comment les lire. Depuis GL 4.3, cette description est découpée en **trois niveaux indépendants** :

```
            Vertex (struct C++)                  sizeof(Vertex) = 24 octets
VBO :  [ x  y  z | r  g  b ][ x  y  z | r  g  b ][ x  y  z | r  g  b ]
         0        12        24                     ← offsets en octets

VAO
 ├─ binding point 0 ──► buffer = vbo, offset = 0, stride = 24        glVertexArrayVertexBuffer
 │        ▲          ▲
 │        │          └───────────────────┐                              glVertexArrayAttribBinding
 ├─ attrib 0 : 3 × GL_FLOAT, relativeoffset 0   ──► layout(location = 0) in vec3 aPosition;
 └─ attrib 1 : 3 × GL_FLOAT, relativeoffset 12  ──► layout(location = 1) in vec3 aColor;
                                                    glVertexArrayAttribFormat + glEnableVertexArrayAttrib
```

- **Attribut** (*attrib index*, = la `location` dans le shader) : *quoi* lire. Combien de composantes, de quel type,
  à quel décalage **dans un sommet** (`relativeoffset`).
- **Binding point** (*binding index*) : *où* lire. Quel buffer, à partir de quel offset, et le **stride** (la
  distance en octets entre deux sommets consécutifs).
- **Lien attrib → binding point** : plusieurs attributs peuvent lire le même binding point. C'est le cas ici, avec
  des données **entrelacées** (position et couleur côte à côte dans chaque sommet).

Pourquoi ce découpage ? Le format ne dépend que de la structure `Vertex`. Le buffer, lui, peut changer : un autre
mesh au même format, c'est **un seul** appel (`glVertexArrayVertexBuffer`) au lieu de tout redécrire. Tu le
réutiliseras au jalon 4.

**Les erreurs classiques sont silencieuses** (aucun message du debug callback, car l'état est valide, juste faux) :
- oublier `glEnableVertexArrayAttrib` : le shader reçoit une constante `(0, 0, 0, 1)` pour tous les sommets. Le
  triangle est dégénéré en un point, et on voit un écran vide ;
- confondre `stride` (taille d'un sommet entier) et `relativeoffset` (position de l'attribut dans le sommet) :
  triangle déformé ou couleurs fausses ;
- `location` du shader ≠ attrib index du VAO : l'attribut lu est le mauvais, ou une constante.

Seule erreur bruyante : dessiner **sans VAO lié**. En profil core, c'est un `GL_INVALID_OPERATION`, et ton callback le dira.

*Pour creuser :* OpenGL Wiki, page « Vertex Specification », section *Separate attribute format* (c'est ce modèle-là,
pas `glVertexAttribPointer`) ; spécification OpenGL 4.6 Core, chapitre 10 « Vertex Specification and Drawing Commands », section 10.3.

### Shader et program : compiler, lier, lire le log
- Un **shader** (`glCreateShader(GL_VERTEX_SHADER)`) est une unité de compilation GLSL. Tu lui donnes son code source
  (`glShaderSource`), puis le driver le compile (`glCompileShader`).
- Un **program** (`glCreateProgram`) assemble un vertex shader et un fragment shader (`glAttachShader`), puis le **link**
  (`glLinkProgram`) vérifie qu'ils s'emboîtent : chaque `in` du fragment shader doit correspondre à un `out` du vertex
  shader, avec le même nom et le même type.
- **Ni la compilation ni le link ne génèrent d'erreur GL en cas d'échec.** Un shader avec une faute de frappe
  « compile » sans bruit côté API, et son statut passe juste à `GL_FALSE`. Il faut le demander
  (`glGetShaderiv(…, GL_COMPILE_STATUS, …)`, `glGetProgramiv(…, GL_LINK_STATUS, …)`) et lire le message du
  compilateur (`glGetShaderInfoLog`, `glGetProgramInfoLog`). NVIDIA renvoie parfois aussi un message
  `SHADER_COMPILER` par le debug output, mais rien ne le garantit : vérifie toujours le statut toi-même.
- Une fois le program lié, les objets shader ne servent plus. On les détache et on les supprime : le program garde le
  code compilé.

L'erreur classique, c'est d'oublier le check du statut. On obtient un program invalide, `glUseProgram` échoue, et on
se retrouve devant un écran sans triangle et un message `INVALID_OPERATION` loin de la vraie cause (la ligne GLSL fautive).

*Pour creuser :* OpenGL Wiki, pages « Shader Compilation » et « GLSL Object » ; spécification OpenGL 4.6 Core,
chapitre 7 « Programs and Shaders » ; *The OpenGL Shading Language 4.60*, section 4.4.1 « Input Layout Qualifiers » (pour `layout(location = …)`).

### Où l'exe cherche ses fichiers (répertoire de travail)
Un chemin relatif comme `"shaders/triangle.vert"` est résolu par rapport au **répertoire de travail du processus**
(*current working directory*, cwd), **pas** par rapport à l'emplacement de l'exe. Or le cwd dépend de **qui lance l'exe** :

| Lancé par | cwd |
|---|---|
| ton `launch.json` actuel (`"cwd": "${fileDirname}"`) | le dossier du **fichier ouvert dans l'éditeur** à ce moment-là (`src/` si tu édites `main.cpp`, `shaders/` si tu édites un shader…) |
| CMake Tools « Run without debugging » | le dossier de l'exe (`out/build/x64-debug`), sauf réglage contraire |
| double-clic dans l'Explorateur | le dossier de l'exe |
| un terminal | le dossier courant du terminal |

Le debrief 001 l'avait anticipé : avec `${fileDirname}`, le chargement réussira ou échouera selon l'onglet actif.
La solution retenue (voir *Décisions prises*) : CMake **injecte à la compilation** le chemin absolu du dossier
`shaders/` des sources, sous forme de macro. Le chargement ne dépend alors plus du cwd. Bonus pour le jalon 2 : l'exe
lit les fichiers **sources**, ce qui est exactement ce que le hot-reload voudra.

*Pour creuser :* documentation CMake, commande `target_compile_definitions` ; doc VS Code, « Debug C++ in Visual Studio Code », attribut `cwd` de `launch.json`.

## Modèle mental

État actuel :
```
main()                                         src/main.cpp
 ├─ GlfwContext context(...)                   ligne ~12 : contexte GL 4.6 core courant, glad chargé
 ├─ EnableGlDebugOutput()                      ligne ~13
 ├─ affichage version / debug context          lignes ~15–22
 │                                             ← création program, VBO, VAO ici (étapes 2–4)
 ├─ boucle (lignes ~24–38) : poll, Échap, clear, swap
 │                                             ← glUseProgram, glBindVertexArray, glDrawArrays entre clear et swap
 │                                             ← glDelete* ici, après la boucle, AVANT la fin du try (étape 6)
 └─ fin du bloc try : ~GlfwContext → fenêtre détruite, contexte GL détruit, glfwTerminate
```

Structure cible :
```
shaders/triangle.vert, shaders/triangle.frag   (nouveaux, GLSL 4.60 core)
src/Shader.h / src/Shader.cpp                  (nouveaux) fonctions libres :
    ReadTextFile(path) → std::string              lève std::runtime_error si le fichier est introuvable
    CreateShaderProgram(vertPath, fragPath) → GLuint   lève std::runtime_error avec l'info log si compil/link échoue
src/main.cpp                                   struct Vertex, données du triangle, VBO + VAO, draw, nettoyage
CMakeLists.txt                                 + Shader.cpp/.h dans add_executable, + définition SHADER_DIR
```

Pourquoi des **fonctions libres** et pas une classe `Shader` RAII ? La roadmap le prévoit au jalon 2 (« Extraire une
petite structure `Shader` »), avec le hot-reload qui en changera le comportement. Faire la classe maintenant, c'est la
faire deux fois. Les fonctions libres d'aujourd'hui en seront le cœur.

Conventions à imiter :
- les erreurs fatales lèvent `std::runtime_error` (comme `GlfwContext`), attrapée par le `catch` de `main` qui affiche `Fatal: …` ;
- helpers internes dans un namespace anonyme, fonctions en PascalCase ;
- sources listées explicitement dans `add_executable` (un `.cpp` oublié donne un `LNK2019`) ;
- indentation 4 espaces (`.editorconfig`), y compris pour les `.vert` / `.frag`.

⚠️ **Couplage caché n° 1 — durée de vie du contexte.** Les objets GL (buffers, VAO, program) appartiennent au
contexte. Les `glDelete*` doivent s'exécuter **pendant que le contexte existe encore**, donc avant la fin du bloc `try`
où vit `context`. Après, les pointeurs glad sont toujours non nuls, mais plus aucun contexte n'est courant : l'appel
est un comportement indéfini (souvent ignoré en silence). C'est exactement la distinction « pointeur chargé » /
« état du contexte » de ton point à retravailler.

⚠️ **Couplage caché n° 2 — `__debugbreak`.** `GlDebug.cpp` (lignes ~122–127) s'arrête sur toute erreur GL en Debug,
debugger attaché ou non. C'est un choix assumé (voir *Décisions prises*) : le build Debug se lance **toujours** avec
`F5`. Les expériences de l'étape 5 provoquent des erreurs exprès : le debugger s'arrêtera sur chacune, et c'est voulu.
Fais `F5` (Continue) pour reprendre, ou arrête la session.

## Plan

> **Niveau de guidage : direct.** La séquence exacte des appels GL est donnée en clair, et la config CMake est commentée
> ligne par ligne. Tu écris le C++ et le GLSL. Le pseudo-code reste replié, pour le cas où tu bloques.

### Étape 1 — Créer `shaders/` et rendre son chemin indépendant du cwd
- **Où :** à créer : `shaders/triangle.vert`, `shaders/triangle.frag` (vides ou presque pour l'instant), `src/Shader.h`,
  `src/Shader.cpp`. À modifier : `CMakeLists.txt` → `add_executable` (lignes ~23–27) et la fin du fichier (après la ligne ~30).
- **Quoi :** l'exe sait où sont les shaders quel que soit le cwd, et sait lire un fichier texte.
- **Pourquoi :** isoler le problème « fichier introuvable » avant d'ajouter le GL. Sinon, un écran vide peut avoir dix causes.

**Référence CMake commentée** (à ajouter après `target_compile_features`) :
```cmake
# Définit la macro SHADER_DIR pour les fichiers .cpp de stylized-renderer uniquement (PRIVATE :
# aucune autre cible ne la reçoit, et rien ne se propage aux cibles qui dépendraient de celle-ci).
# ${CMAKE_CURRENT_SOURCE_DIR} = dossier qui contient ce CMakeLists.txt, en chemin absolu avec des /.
# Les guillemets font partie de la valeur : en C++, SHADER_DIR vaudra le littéral "C:/Users/.../shaders".
target_compile_definitions(stylized-renderer PRIVATE
  SHADER_DIR="${CMAKE_CURRENT_SOURCE_DIR}/shaders"
)
```
Et ajoute `src/Shader.cpp src/Shader.h` dans `add_executable`.

**Dans `Shader.h` / `Shader.cpp` :** déclare et implémente `std::string ReadTextFile(const std::string& path)` :
- ouvre un `std::ifstream`. Si l'ouverture échoue, lève `std::runtime_error` **avec le chemin dans le message**
  (c'est ce message qui te fera gagner du temps le jour où le chemin sera faux) ;
- lis tout le contenu dans une `std::string` et renvoie-la.

En C++, deux littéraux de chaîne adjacents sont concaténés à la compilation : `SHADER_DIR "/triangle.vert"` est un seul
littéral. Pour tester, dans `main` après `EnableGlDebugOutput()`, affiche le contenu de `triangle.vert` (mets-y un
commentaire GLSL, `// hello`).

- **Attention :**
  - **reconfigure** après avoir modifié `CMakeLists.txt` (CMake Tools le fait au build, mais vérifie) : la macro
    n'existe qu'à partir de là. Rappel du guide 001 : configure ≠ build ;
  - si IntelliSense souligne `SHADER_DIR` comme non défini alors que le build passe, c'est le même symptôme que
    `[[nodiscard]]` au debrief 001 : IntelliSense n'utilise pas la config de CMake Tools. Correctif :
    `"C_Cpp.default.configurationProvider": "ms-vscode.cmake-tools"` dans `.vscode/settings.json`. Ça corrigera les deux ;
  - le chemin est absolu et propre à ta machine : l'exe n'est pas « déplaçable ». C'est assumé pour ce projet (voir *Décisions prises*).
- **Résultat intermédiaire :** `// hello` s'affiche dans la console. Teste avec un nom de fichier faux : tu dois voir
  `Fatal: … chemin complet …` et un code de retour 1, sans crash. Change d'onglet actif dans VS Code avant `F5` :
  ça marche toujours. **Commit.**

<details><summary>Indice 1 — piste</summary>

`std::ifstream` + un `std::ostringstream` dans lequel on « verse » tout le flux du fichier d'un coup. Pas besoin de
lire ligne par ligne.
</details>
<details><summary>Indice 2 — plus précis</summary>

`if (!file)` après la construction de l'`ifstream` teste l'échec d'ouverture. `stream << file.rdbuf();` copie tout
le contenu, puis `stream.str()` renvoie la `std::string`.
</details>
<details><summary>Indice 3 — pseudo-code</summary>

```
string ReadTextFile(path)
    file = ifstream(path)
    si !file → throw runtime_error("Cannot open file: " + path)
    ss = ostringstream
    ss << file.rdbuf()
    return ss.str()

// main.cpp, temporaire
cout << ReadTextFile(SHADER_DIR "/triangle.vert")
```
</details>

### Étape 2 — Compiler et lier un program, avec des erreurs lisibles
- **Où :** `src/Shader.h` / `src/Shader.cpp` → nouvelle fonction `GLuint CreateShaderProgram(const std::string& vertPath, const std::string& fragPath)`,
  plus un helper `CompileShader` dans le namespace anonyme. Le header expose `GLuint`, donc il inclut `<glad/gl.h>`.
  C'est légitime ici (contrairement à `GlDebug.h`, qui n'en avait pas besoin).
- **Quoi :** passer de deux fichiers texte à un program GL prêt à l'emploi, ou à une exception qui cite le log du compilateur.
- **Pourquoi :** relis *Shader et program*. Sans ces checks, une faute GLSL devient un écran vide inexplicable.

**Séquence pour un shader** (`CompileShader(GLenum type, const std::string& path)` → `GLuint`) :
1. `std::string source = ReadTextFile(path);` puis `const char* text = source.c_str();`. Garde `source` en vie jusqu'après `glShaderSource`.
2. `GLuint shader = glCreateShader(type);` avec `type` = `GL_VERTEX_SHADER` ou `GL_FRAGMENT_SHADER`.
3. `glShaderSource(shader, 1, &text, nullptr);` : 1 chaîne, longueur `nullptr` = terminée par `\0`.
4. `glCompileShader(shader);`
5. `GLint ok = 0; glGetShaderiv(shader, GL_COMPILE_STATUS, &ok);`
6. Si `ok == GL_FALSE` :
   - `GLint logLength = 0; glGetShaderiv(shader, GL_INFO_LOG_LENGTH, &logLength);` (inclut le `\0`) ;
   - alloue une `std::string` (ou un `std::vector<char>`) de cette taille, puis `glGetShaderInfoLog(shader, logLength, nullptr, buffer)` ;
   - `glDeleteShader(shader);` **avant** de lever l'exception (sinon il fuit) ;
   - `throw std::runtime_error(path + ":\n" + log);` : le chemin dans le message dit *quel* fichier est en faute.
7. Sinon, renvoie `shader`.

**Séquence pour le program** (`CreateShaderProgram`) :
1. `vs = CompileShader(GL_VERTEX_SHADER, vertPath);` puis `fs = CompileShader(GL_FRAGMENT_SHADER, fragPath);`
   (si `fs` échoue, `vs` fuit. Supprime-le dans ce cas si tu veux être propre, ou accepte la fuite : le programme s'arrête de toute façon) ;
2. `GLuint program = glCreateProgram();`
3. `glAttachShader(program, vs);` et `glAttachShader(program, fs);`
4. `glLinkProgram(program);`
5. `glGetProgramiv(program, GL_LINK_STATUS, &ok);`. Si échec : même schéma qu'au-dessus, avec `GL_INFO_LOG_LENGTH`
   et `glGetProgramInfoLog`, `glDeleteProgram`, puis `throw` ;
6. dans tous les cas : `glDetachShader` ×2, puis `glDeleteShader` ×2. Le program garde le code lié ;
7. renvoie `program`.

**Les shaders minimaux** pour tester la plomberie : la première ligne de chaque fichier est `#version 460 core`.
Le `.frag` déclare `out vec4 fragColor;` et y écrit une couleur constante. Le `.vert` peut, pour l'instant, se
contenter d'un `main` qui écrit `gl_Position = vec4(0.0, 0.0, 0.0, 1.0);`.

Dans `main`, après `EnableGlDebugOutput()` (et à la place de l'affichage de l'étape 1) :
`GLuint program = CreateShaderProgram(SHADER_DIR "/triangle.vert", SHADER_DIR "/triangle.frag");`.

- **Casse-le exprès :** retire un `;` dans le `.frag` et relance **sans recompiler** (le fichier est relu au
  lancement). Tu dois obtenir `Fatal: C:/…/triangle.frag:` suivi du message NVIDIA, avec **numéro de ligne**
  (format du genre `0(4) : error C0000: …` : `0` = index de la chaîne source, `(4)` = la ligne). Puis renomme
  `fragColor` en `outColor` dans un seul des deux endroits où il apparaît, pour voir l'erreur de compilation sur un identifiant inconnu. Répare.
- **Résultat intermédiaire :** rien de nouveau à l'écran (cornflower blue), aucune erreur en console, et des erreurs
  GLSL lisibles quand tu casses un shader. **Commit.**

<details><summary>Indice 1 — piste</summary>

Le schéma « demander la taille, allouer, demander le contenu » est le même pour le shader et le program. Seuls les
noms de fonctions changent (`glGetShader*` / `glGetProgram*`).
</details>
<details><summary>Indice 2 — plus précis</summary>

`std::string log(logLength, '\0');` puis `glGetShaderInfoLog(shader, logLength, nullptr, log.data());`.
`log.data()` est non-`const` en C++17 et plus. Le `\0` final reste dans la string : tu peux faire un
`log.resize(logLength - 1)` si l'affichage te gêne.
</details>
<details><summary>Indice 3 — pseudo-code</summary>

```
namespace {
  GLuint CompileShader(type, path)
      source = ReadTextFile(path); text = source.c_str()
      shader = glCreateShader(type)
      glShaderSource(shader, 1, &text, nullptr)
      glCompileShader(shader)
      glGetShaderiv(shader, GL_COMPILE_STATUS, &ok)
      si !ok :
          glGetShaderiv(shader, GL_INFO_LOG_LENGTH, &len)
          log = string(len) ; glGetShaderInfoLog(shader, len, nullptr, log.data())
          glDeleteShader(shader)
          throw runtime_error(path + ":\n" + log)
      return shader
}

GLuint CreateShaderProgram(vertPath, fragPath)
    vs = CompileShader(GL_VERTEX_SHADER, vertPath)
    fs = CompileShader(GL_FRAGMENT_SHADER, fragPath)
    program = glCreateProgram()
    attach vs, fs ; glLinkProgram(program)
    detach vs, fs ; delete vs, fs
    glGetProgramiv(program, GL_LINK_STATUS, &ok)
    si !ok : lire log (glGetProgramInfoLog), glDeleteProgram(program), throw
    return program
```
(Détacher/supprimer avant de tester le statut est valide : le log et le statut appartiennent au program.)
</details>

### Étape 3 — Premier triangle sans buffer (`gl_VertexID`)
- **Où :** `shaders/triangle.vert` ; `src/main.cpp` → avant la boucle (création d'un VAO vide) et dans la boucle,
  entre `glClear` et `context.SwapBuffers()` (lignes ~34–37).
- **Quoi :** un triangle blanc, dont les positions sont écrites **en dur dans le vertex shader**, sans aucun VBO.
- **Pourquoi :** valider program + draw call **seuls**. Si l'étape 4 donne un écran vide, tu sauras que le coupable est
  le VAO ou le VBO, pas les shaders. Bonus : c'est exactement la technique du *fullscreen triangle* du jalon 5.

**Vertex shader :** déclare un tableau constant de 3 `vec2` (par exemple `(-0.5, -0.5)`, `(0.5, -0.5)`, `(0.0, 0.5)`),
puis écris `gl_Position = vec4(positions[gl_VertexID], 0.0, 1.0);`. `gl_VertexID` est l'index du sommet en cours de
traitement (0, 1, 2 pour `glDrawArrays(…, 0, 3)`). Le `.frag` écrit du blanc.

**Séquence côté C++ :**
1. avant la boucle : `GLuint vao = 0; glCreateVertexArrays(1, &vao);`. Un VAO **vide**, mais obligatoire en profil
   core pour tout draw call ;
2. dans la boucle, après `glClear` :
   1. `glUseProgram(program);`
   2. `glBindVertexArray(vao);`
   3. `glDrawArrays(GL_TRIANGLES, 0, 3);` : mode, premier sommet, **nombre de sommets** (pas de triangles).

- **Attention :** `glUseProgram` et `glBindVertexArray` modifient l'état du contexte, et ils y **restent** jusqu'au
  prochain changement. Les appeler à chaque frame n'est pas obligatoire avec un seul objet, mais c'est la bonne
  habitude : chaque draw déclare ce dont il a besoin. Le jour où tu auras deux objets, ce sera indispensable.
- **Résultat intermédiaire :** un triangle blanc au centre de la fenêtre. Change une coordonnée en `1.5` et relance
  sans recompiler : le triangle est coupé au bord, c'est le clipping hors de `[-1, 1]`. **Commit.**

<details><summary>Si l'écran reste uni</summary>

1. Aucune ligne `[GL …] ERROR` dans la console ? Sinon, lis-la d'abord ;
2. le draw est bien **entre** `glClear` et `SwapBuffers` (un clear *après* le draw l'efface) ;
3. `#version 460 core` est bien la première ligne des deux shaders ;
4. la couleur du `.frag` n'est pas, par hasard, cornflower blue.
</details>

### Étape 4 — Les sommets dans un VBO, décrits par le VAO (DSA) ⭐ étape porteuse
- **Où :** `src/main.cpp` → au-dessus de `main` (la struct `Vertex`), et avant la boucle (les données et la création
  du VBO, puis la description du VAO créé à l'étape 3) ; `shaders/triangle.vert`.
- **Quoi :** les positions quittent le shader pour venir d'un buffer. Le triangle reste blanc à ce stade : seule l'origine des positions change.
- **Pourquoi :** relis *Buffers en DSA* et *Le VAO : format, binding point, buffer*. C'est le cœur de la tâche, et le
  modèle que tu réutiliseras pour chaque mesh jusqu'au glTF.

**Données :** une `struct Vertex { float position[3]; float color[3]; };`, puis un tableau de 3 `Vertex`
(`static const` ou `constexpr`). Remplis déjà les couleurs, en rouge, vert et bleu purs, même si elles ne sont pas
encore lues. Le z vaut `0.0`.

**Séquence, dans cet ordre :**
1. **VBO**
   1. `GLuint vbo = 0; glCreateBuffers(1, &vbo);`
   2. `glNamedBufferStorage(vbo, sizeof(vertices), vertices, 0);` : taille **en octets** du tableau entier, pointeur
      vers les données, flags `0` (statique).
2. **VAO** (le `vao` de l'étape 3)
   1. `glVertexArrayVertexBuffer(vao, 0, vbo, 0, sizeof(Vertex));` : binding point `0` ← `vbo`, à partir de
      l'octet `0`, stride = taille d'un sommet entier ;
   2. `glEnableVertexArrayAttrib(vao, 0);` : active l'attribut 0 ;
   3. `glVertexArrayAttribFormat(vao, 0, 3, GL_FLOAT, GL_FALSE, offsetof(Vertex, position));` : attribut 0 =
      3 floats, non normalisés, à l'offset de `position` **dans** un `Vertex` (`offsetof`, dans `<cstddef>`) ;
   4. `glVertexArrayAttribBinding(vao, 0, 0);` : l'attribut 0 lit le binding point 0.
3. **Vertex shader :** remplace le tableau constant par `layout(location = 0) in vec3 aPosition;` et
   `gl_Position = vec4(aPosition, 1.0);`.

Rien ne change dans la boucle : `glBindVertexArray(vao)` active maintenant un VAO qui sait lire le VBO.

- **Attention :**
  - `sizeof(vertices)` fonctionne parce que `vertices` est un **tableau**. Si tu passes par un pointeur ou une fonction,
    `sizeof` donne la taille du pointeur (8 octets) et le buffer ne contient qu'un bout de sommet. Avec un `std::array`, utilise `sizeof(Vertex) * vertices.size()` ;
  - les deux zéros de `glVertexArrayAttribBinding(vao, 0, 0)` n'ont **pas** le même sens : le premier est l'attribut
    (la `location`), le second le binding point. Ils valent tous les deux 0 aujourd'hui par coïncidence. À l'étape 5, l'attribut 1 lira aussi le binding point 0 ;
  - le debug output de NVIDIA peut signaler la création du buffer (« … will use VIDEO memory … »). C'est une
    notification, coupée par ton filtre : rien ne doit s'afficher.
- **Résultat intermédiaire :** le même triangle blanc qu'à l'étape 3, mais aux positions du tableau C++. Pour te
  convaincre que ce sont bien elles, déplace un sommet dans le tableau et recompile. **Commit.**

<details><summary>Indice 1 — piste</summary>

Chaque appel `glVertexArray*` répond à une seule question : *où* sont les octets (binding point), *comment* lire un
attribut (format), *quel* attribut lit *quel* binding point (binding), *est-ce que* l'attribut est actif (enable). Si
un triangle n'apparaît pas, reprends ces quatre questions une par une.
</details>
<details><summary>Indice 2 — plus précis</summary>

`offsetof(Vertex, position)` vaut 0 et `offsetof(Vertex, color)` vaut 12. `sizeof(Vertex)` vaut 24 : la struct
ne contient que des `float`, donc pas de padding. Affiche ces trois valeurs une fois pour le vérifier.
</details>
<details><summary>Indice 3 — pseudo-code</summary>

```
struct Vertex { float position[3]; float color[3]; };
const Vertex vertices[] = { {{-0.5,-0.5,0},{1,0,0}}, {{0.5,-0.5,0},{0,1,0}}, {{0,0.5,0},{0,0,1}} };

glCreateBuffers(1, &vbo)
glNamedBufferStorage(vbo, sizeof(vertices), vertices, 0)

glCreateVertexArrays(1, &vao)                                   // déjà fait à l'étape 3
glVertexArrayVertexBuffer(vao, /*binding*/0, vbo, /*offset*/0, /*stride*/sizeof(Vertex))
glEnableVertexArrayAttrib(vao, /*attrib*/0)
glVertexArrayAttribFormat(vao, 0, 3, GL_FLOAT, GL_FALSE, offsetof(Vertex, position))
glVertexArrayAttribBinding(vao, /*attrib*/0, /*binding*/0)

// triangle.vert
layout(location = 0) in vec3 aPosition;
main: gl_Position = vec4(aPosition, 1.0);
```
</details>

### Étape 5 — Couleur par sommet et interpolation, puis casse-le exprès
- **Où :** `src/main.cpp` (description du VAO, juste après celle de l'attribut 0) ; `shaders/triangle.vert` et `shaders/triangle.frag`.
- **Quoi :** le triangle passe du blanc au dégradé rouge/vert/bleu.
- **Pourquoi :** voir l'interpolation des varyings de tes propres yeux, et constater qu'un même binding point nourrit deux attributs.

**Séquence C++ (attribut 1) :** les mêmes trois appels que pour l'attribut 0, avec l'index `1`, l'offset
`offsetof(Vertex, color)` et toujours le binding point `0` : `glEnableVertexArrayAttrib`,
`glVertexArrayAttribFormat`, `glVertexArrayAttribBinding`. **Aucun** nouvel appel `glVertexArrayVertexBuffer` : le
buffer et le stride sont déjà décrits.

**GLSL :**
- `.vert` : `layout(location = 1) in vec3 aColor;` et `out vec3 vColor;`. Dans `main`, `vColor = aColor;` ;
- `.frag` : `in vec3 vColor;` (même nom, même type que le `out`), puis `fragColor = vec4(vColor, 1.0);`.

**Résultat :** sommets rouge, vert et bleu, dégradé continu à l'intérieur. Change une couleur dans le `.frag` (par
exemple `vColor * 0.5`) et relance **sans recompiler** : c'est la définition de « fini » du jalon.

**Casse-le exprès** (une expérience à la fois, lance avec `F5` à cause du `__debugbreak`, et note pour chacune si le
debug callback a parlé ou non) :
1. **`flat`** : ajoute `flat` devant `out vec3 vColor` **et** devant `in vec3 vColor`. Le triangle devient uni, de la
   couleur d'un seul sommet (le *provoking vertex*, le dernier par défaut). Retire.
2. **Attribut non activé** : commente `glEnableVertexArrayAttrib(vao, 0)`. Que vois-tu, et pourquoi n'y a-t-il aucune
   erreur ? (Relis *Le VAO*.) Puis la même chose pour l'attribut 1 : quelle couleur obtiens-tu, et pourquoi celle-là ?
3. **Stride faux** : remplace `sizeof(Vertex)` par `3 * sizeof(float)` dans `glVertexArrayVertexBuffer`. Dessine sur
   papier quels octets chaque sommet lit maintenant, et vérifie que ça explique l'image.
4. **Pas de VAO** : remplace `glBindVertexArray(vao)` par `glBindVertexArray(0)`. Ici le callback doit parler
   (`GL_INVALID_OPERATION` sur `glDrawArrays`). Compare avec le cas 2.
5. **Varying mal nommé** : renomme `vColor` en `vColour` dans le `.frag` seulement. Erreur de **link** (pas de
   compilation) : chaque shader est valide seul, c'est leur interface qui ne colle pas.

- **Résultat intermédiaire :** dégradé RGB, expériences faites et annulées. **Commit.**

<details><summary>Indice 3 — pseudo-code GLSL</summary>

```
// triangle.vert
#version 460 core
layout(location = 0) in vec3 aPosition;
layout(location = 1) in vec3 aColor;
out vec3 vColor;
main: gl_Position = vec4(aPosition, 1.0); vColor = aColor;

// triangle.frag
#version 460 core
in vec3 vColor;
out vec4 fragColor;
main: fragColor = vec4(vColor, 1.0);
```
</details>

### Étape 6 — Libérer les objets GL au bon moment
- **Où :** `src/main.cpp`, après la boucle `while`, **dans** le bloc `try` (avant la ligne ~39).
- **Quoi :** `glDeleteVertexArrays(1, &vao);`, `glDeleteBuffers(1, &vbo);`, `glDeleteProgram(program);`.
- **Pourquoi :** relis le *couplage caché n° 1*. Détruire le contexte libère de toute façon ses objets, donc rien ne
  fuirait ici. Mais au jalon 2, avec le hot-reload, tu créeras et détruiras des programs en cours de route : autant
  prendre maintenant l'habitude de libérer **explicitement**, dans le bon ordre de durée de vie.
- **Attention :** quand tu passeras au RAII (jalon 2), un wrapper déclaré **après** `context` dans `main` sera détruit
  **avant** lui, donc au bon moment. C'est le même raisonnement sur l'ordre de destruction que pour
  `Library` / `m_window` au guide 001. S'il était déclaré avant (ou global), ses `glDelete*` s'exécuteraient sans contexte.
- **Résultat :** fermeture par Échap propre, aucun message du callback à la sortie. **Commit.**

## Vérification
- **Build :** `F7` sans nouveau warning (au moins sur tes fichiers), puis `F5`.
- **Ce que tu dois observer :**
  - un triangle aux sommets rouge (bas gauche), vert (bas droite) et bleu (haut), avec un dégradé continu, sur fond cornflower blue ;
  - console : seulement les lignes habituelles (version, `Debug context: yes`, marqueur `Debug output enabled`). Aucune ligne `ERROR` ;
  - modifier le `.frag` puis relancer, **sans build**, change le rendu ;
  - une faute dans un shader donne `Fatal: <chemin>:` + le log du driver avec numéro de ligne, et un code de sortie 1 ;
  - le chargement marche quel que soit l'onglet actif dans VS Code au moment du `F5`.
  - Redimensionner la fenêtre déforme ou décentre le triangle : c'est **normal**, le viewport n'est pas encore mis à jour (jalon 3).
- **La tâche est finie quand :** tout ce qui précède est vrai, les expériences de l'étape 5 sont annulées, le code est
  commité, et tu sais expliquer avec tes mots :
  1. pourquoi l'intérieur du triangle est un dégradé alors que tu n'as donné que trois couleurs, et combien de fois
     tournent le vertex shader et le fragment shader ;
  2. ce que décrivent respectivement `glVertexArrayVertexBuffer`, `glVertexArrayAttribFormat` et
     `glVertexArrayAttribBinding`, et ce qu'il faudrait changer pour mettre positions et couleurs dans **deux** buffers séparés ;
  3. pourquoi un `glEnableVertexArrayAttrib` oublié ne déclenche aucune erreur, alors qu'un VAO absent en déclenche une ;
  4. pourquoi le chemin `SHADER_DIR` marche quel que soit le cwd, et ce que ça coûte ;
  5. pourquoi les `glDelete*` doivent précéder la destruction de `context`, alors que les pointeurs glad sont encore non nuls à ce moment-là.

## Décisions prises
- **Résolution du chemin des shaders — macro `SHADER_DIR` injectée par CMake** (décidé le 2026-12-02). CMake inscrit à la
  compilation le chemin absolu de `shaders/` dans les sources, via `target_compile_definitions(… PRIVATE SHADER_DIR="…")`
  (référence commentée à l'étape 1). Raisons : le chargement marche quel que soit le lanceur, et l'exe lit les fichiers
  **sources**, donc modifier un `.frag` ne demande aucun build (ce qui prépare le hot-reload du jalon 2). Alternatives
  écartées : un chemin relatif + `cwd` dans `launch.json` (dépend de qui lance l'exe) ; une copie post-build à côté de
  l'exe (rebuild obligatoire, et le hot-reload surveillerait la copie). Coût accepté : l'exe n'est pas déplaçable sur une
  autre machine. Le `cwd` de `launch.json` n'a plus d'effet sur les shaders. Tu peux le passer à `${workspaceFolder}`
  pour que rien ne dépende de l'onglet actif, mais ce n'est pas requis.
- **`__debugbreak` sans `IsDebuggerPresent()`** (décidé le 2026-12-02). Le build Debug se lance toujours sous debugger
  (`F5`). Conséquence à garder en tête : un exe Debug lancé hors debugger (Explorateur, terminal) plantera à la première
  erreur GL, avec une exception *breakpoint* non gérée. Ce sera le signe qu'il a été lancé du mauvais endroit, pas un bug du rendu.

## Décisions ouvertes
- **Où vit le code shader :** (A) fonctions libres `ReadTextFile` / `CreateShaderProgram` dans `Shader.h/.cpp` ; (B) tout dans `main.cpp` ;
  (C) classe `Shader` RAII dès maintenant. *Recommandé : A.* `main` reste lisible, et la tâche 1 du jalon 2 enveloppera
  ces fonctions dans une structure sans tout réécrire. C anticipe une tâche planifiée et grossit cette session.
- **Layout des sommets :** (A) `struct Vertex` entrelacée + `offsetof` / `sizeof(Vertex)` ; (B) tableau de `float` brut
  avec offsets calculés à la main (`3 * sizeof(float)`) ; (C) deux buffers séparés (positions, couleurs).
  *Recommandé : A.* Le compilateur calcule offsets et stride, ce qui supprime la classe d'erreurs de l'expérience 3, et
  c'est la forme naturelle pour le `Mesh` du jalon 4. C est un bon exercice (question 2 de la vérification), pas un bon défaut.
- **Stockage du VBO :** (A) `glNamedBufferStorage` (immuable, flags `0`) ; (B) `glNamedBufferData` (mutable, `GL_STATIC_DRAW`).
  *Recommandé : A.* Les données ne changent jamais, et l'immuabilité est un contrat clair pour toi comme pour le driver.
  B est ce que montre LearnOpenGL. Il reste valide, mais il permet des réallocations dont tu n'as pas besoin.

## Pour aller plus loin (optionnel)
- **Nommer tes objets :** `glObjectLabel(GL_BUFFER, vbo, -1, "Triangle VBO")`, et de même pour le VAO
  (`GL_VERTEX_ARRAY`) et le program (`GL_PROGRAM`). Ces noms apparaîtront dans RenderDoc à la tâche suivante, et dans
  les messages du debug output.
- **Deux buffers séparés :** réponds à la question 2 de la vérification en le faisant : un VBO de positions sur le
  binding point 0, un VBO de couleurs sur le binding point 1. Puis reviens à l'entrelacé.
- **Un deuxième triangle avec le même VAO :** ajoute 3 sommets au tableau et passe le `count` de `glDrawArrays` à 6.
  Puis essaie `glDrawArrays(GL_TRIANGLES, 3, 3)` pour ne dessiner que le second : le paramètre `first` est un index de sommet.

<!-- La section « ## Debrief » est ajoutée ici par /debrief. -->

## Debrief — 2026-12-04

**Verdict : terminé avec réserves.**

**Vérification**
- Build MSVC Debug depuis zéro (dossier temporaire, `/W4`) : OK, exit 0. Aucun nouveau warning ; restent les deux C4100 de `GlDebug.cpp`.
- Exe lancé avec un cwd **hors du projet** : les shaders se chargent, ce qui prouve l'indépendance vis-à-vis du cwd. Console : seulement le marqueur `Debug output enabled`, aucune ligne `ERROR`.
- D'après l'utilisateur : triangle RGB avec dégradé ; `.frag` modifié puis relancé sans build → le rendu change ; une faute GLSL donne un message avec numéro de ligne ; expériences de l'étape 5 faites (triangle absent, sans couleur, déformé ou recoloré selon les cas).
- Non confirmé : que l'expérience 4 (pas de VAO) a bien déclenché le callback, contrairement à l'expérience 2.
- Historique : un commit par étape, y compris le triangle `gl_VertexID` intermédiaire.

**Remarques**
- Réussi : VAO DSA juste du premier coup (un seul `glVertexArrayVertexBuffer`, deux attributs sur le binding point 0, `offsetof` / `sizeof(Vertex)`, initialiseurs désignés) ; compilation et link avec statut, info log, chemin dans le message, shader supprimé avant le `throw`, détachement et suppression après le link ; `glDelete*` dans le `try`, après la boucle.
- Corrigé pendant le debrief (pas encore commité) : `<stdexcept>` et `<cstddef>` explicites ; les deux chemins dans l'erreur de link ; retours à la ligne finaux.
- Laissé en l'état, assumé : fuite de `vs` si `fs` ne compile pas. À traiter au jalon 2 : le hot-reload exécutera ce code à chaque sauvegarde.
- Mineur : le `\0` final reste dans le log ; `insert_final_newline` pourrait aller dans `.editorconfig`.

**Check de compréhension**
1. Nombre d'exécutions VS/FS et dégradé : juste (3 exécutions du VS, une du FS par fragment). Nuance : l'interpolation est faite par l'étage **fixe** entre rasterisation et fragment shader. Le FS reçoit une valeur déjà interpolée, il n'interpole rien.
2. Deux VBO séparés : partiel. Il faut bien un second `glVertexArrayVertexBuffer` et rebrancher l'attribut 1 par `glVertexArrayAttribBinding`. Ce qui manquait : il se branche sur un **binding point** (1), pas sur « l'index du VBO » ; chaque binding point a **son propre stride** (`3 * sizeof(float)` pour chaque buffer) ; le `relativeoffset` de la couleur repasse à `0`, puisqu'il est relatif à un sommet de *son* buffer.
3. `glDelete*` après la destruction de `context` : inexact. Il n'y aurait **pas** de fuite : détruire le contexte libère tous ses objets. Le vrai problème, c'est que les appels partent dans le vide. Le pointeur glad vise une fonction du driver, toujours chargée. Cette fonction agit sur le contexte **courant**, et il n'y en a plus : comportement indéfini, en général ignoré en silence. La fuite du hot-reload est un autre sujet : un vieux program jamais supprimé **pendant** que le contexte vit.

**À retenir** : un binding point = un buffer + un stride, et les offsets d'attribut sont relatifs à un sommet de ce buffer ; l'interpolation est un étage fixe ; pointeur glad chargé ≠ contexte courant présent.
