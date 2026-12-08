# Suite de tests — ircserv

Tests d'integration boite-noire : chaque module lance son propre
`./ircserv` sur un port libre et le pilote avec de vraies sockets IRC.

## Lancer

```bash
./test/run_tests.sh                     # tout
./test/run_tests.sh -k join             # juste les tests dont le nom matche "join"
python3 -m unittest test.test_04_join -v # un module precis, depuis la racine
```

Le script recompile (`make`), tue les `ircserv` restants (sinon le
`bind()` echoue et les tests parlent a un vieux serveur), puis lance
`python3 -m unittest discover`.

Aucune dependance : **python3 stdlib uniquement** (`unittest`, `socket`,
`select`, `subprocess`). Le module valgrind se saute tout seul si
`valgrind` n'est pas installe.

## Contenu

| Module | Ce qui est couvert |
|---|---|
| `test_00_cli` | arguments invalides (0, 1, 3+), ports invalides (0, >65535, lettres), port 65535 valide, double bind |
| `test_01_registration` | burst 001→422, cible du 001, ordres NICK/USER inverses, sans PASS → 451, mauvais PASS → 464, 431/432/433/461/462/468, minuscules, UTF-8 |
| `test_02_cap` | LS (avec/sans version), LIST, REQ → NAK, END, 410, handshake complet d'irssi |
| `test_03_ping` | PONG, token avec `:`, sans argument → 409, mauvais serveur → 402 |
| `test_04_join` | creation, broadcast au present, multi-canaux `#a,#b` (+ cles), 403/461/451, canal vide detruit, insensible a la casse, `&chan` |
| `test_05_part` | broadcast (soi + autres), raison, 442/403/461, multi-canaux, canal detruit si vide |
| `test_06_privmsg` | canal, prive, 404 non-membre, 401/403/411/412, cibles multiples mixtes, UTF-8 |
| `test_07_topic` | 331/332, broadcast du changement, vu au JOIN, 403/442/461, +t → 482, troncature TOPICLEN |
| `test_08_names` | 353/366, canal inconnu → 403, NAMES global, prefixe `@`, apres depart |
| `test_09_kick` | kick par op, raison par defaut, 482/441/403/442/461, rejoin possible, canal vide detruit |
| `test_10_mode` | 324, 368, +i/-i (473), +t, +k (475, cle cachee aux non-membres), +l (471), +o/-o, 482, 472, 696, modes combines, pas de broadcast no-op |
| `test_11_quit` | broadcast QUIT avec/sans raison, deco sauvage → `Client quit`, un QUIT par canal partage, temoin non partage silencieux, canal vide detruit |
| `test_12_robustness` | 421, lignes vides, espaces multiples, fragmentation TCP, 10 lignes en un paquet, ligne 2000 chars, dechets binaires, `\0`, 30 messages d'affilee, deco brutale, nick libere apres QUIT |
| `test_13_concurrency` | 10 clients, tous recoivent, 20 connect/deconnect rapides, registrations entremelees, course sur un nick, canal survit au depart de l'op |
| `test_14_valgrind` | scenario complet (registration, canal, modes, kick, part, quit) sous valgrind + arret SIGINT : **0 fuite, 0 erreur** exigees |

## Le harness (`harness.py`)

- `IrcClient` : mini client non bloquant — `send()`, `expect(regex)`,
  `expect_code(433)`, `drain()` (lit jusqu'au calme), `register()`,
  `join()`, `wait_eof()`.
- `ServerFixture` : port libre (bind(0)), verifie que le process est
  **vivant** avant de tester (un `bind()` qui echoue echoue le test
  immediatement au lieu de parler a un vieux serveur), arret SIGINT.
- `IrcTestCase` : un serveur par classe de tests, fermeture de tous les
  clients dans `tearDown`.

## Regles du protocole verifiees (a garder en tete)

- le client n'est "connecte" qu'apres `001` avec **son nick dans le champ
  `<client>`** (c'etait le bug irssi) ;
- `QUIT` est diffuse a tous les canaux de l'utilisateur, un ligne par
  canal partage, raisonne `:nick!user@host QUIT :<raison>` ;
- les listes separees par des virgules (`JOIN #a,#b cle`) sont decoupees
  par chaque commande, jamais globalement dans le parseur ;
- un canal vide est detruit (pas de membre fantome au prochain JOIN) ;
- le createur d'un canal est operateur (`@` dans le NAMES).

## Limites connues / bizarreries constatees

- `checkPassword` construit `std::runtime_error` **sans le `throw`** :
  un mot de passe de plus de 1024 caracteres est accepte silencieusement
  (sources/namespace/helper/checkpassword.cpp) — non teste ici.
- `NAMES #inconnu` renvoie 403 puis 366 avec un nom de canal vide
  (`:ircserv 366 nick  :End of /NAMES list`) — double espace.

## Bugs du serveur trouves par la suite (et corriges)

1. **Crash `std::bad_alloc` / use-after-free** : `JOIN #Alpha` (casse
   mixee) laissait deux entrees dans la map de canaux (le nom brut NULL
   via `operator[]` + le nom lowercased), et le nettoyage effacait la
   mauvaise cle en vidant le canal → pointeur dangling au JOIN suivant.
   C'est aussi la cause probable du segfault `getMemberList` du TODO.
   Fix : `find()` dans Join + effacement par cle lowercased dans
   `_cleanupUserChannels`, tous les lookups lowercases.
2. **PART doublait la commande dans la raison** : `PART #chan :brb`
   diffusait `PART #chan :PART #chan :brb` (`getRawMessage()` au lieu
   de `getTextMessage()`). Le PART echoit maintenant le nom canonique
   du canal comme JOIN / KICK.
3. **Ligne vide repondait 421** avec un nom de commande vide ; une
   ligne vide est maintenant ignoree en silence (RFC 1459).
4. **Insensibilite a la casse des canaux** : les commandes
   JOIN/PART/KICK/TOPIC/NAMES/PRIVMSG/MODE cherchent toutes par la cle
   lowercased — `#Alpha`, `#alpha` et `#ALPHA` designent le meme canal.
