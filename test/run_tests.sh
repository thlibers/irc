#!/usr/bin/env bash
#
# run_tests.sh — suite de tests complete pour ircserv
#
#   ./test/run_tests.sh              tout lancer
#   ./test/run_tests.sh -k pattern   ne lancer que les tests matchant "pattern"
#   ./test/run_tests.sh test_04_join.py     un module en particulier
#
set -u

cd "$(dirname "$0")/.."
ROOT=$(pwd)

# 1. build (rapide si rien n'a change)
echo "== build =="
make -s || { echo "BUILD FAILED"; exit 1; }

# 2. tuer tout ircserv stale : un ancien serveur sur le port ferait
#    echouer le lancement (bind) et fausserait les resultats
pkill -x ircserv 2>/dev/null && { echo "== ancien(s) serveur(s) tue(s) =="; sleep 0.3; }

# 3. lancer la suite
echo "== tests =="
python3 -m unittest discover -s test -v "$@"
RC=$?

echo
if [ $RC -eq 0 ]; then
    echo "SUITE: OK (tout est vert)"
else
    echo "SUITE: ECHECS (voir ci-dessus)"
fi
exit $RC
