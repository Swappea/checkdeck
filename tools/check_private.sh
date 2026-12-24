#!/bin/bash
# Paths and addresses from somebody's own PC do not belong in a public repository.
cd "$(dirname "$0")/.." || exit 2
found=0
look() {   # what it is, the pattern
  if git grep -nIiE "$2" -- . ':!SDK' ':!package-lock.json' ':!tools/check_private.sh'; then
    echo "^ $1"
    found=1
  fi
}
look "a home folder" '([a-z]:[\\/]+users|/home|/users)[\\/]+[a-z0-9_.-]+'
look "an e-mail address" '[a-z0-9._%+-]+@[a-z0-9-]+(\.[a-z0-9-]+)*\.(com|net|org|io|dev|de|in|uk)\b'
look "an address in somebody's own network" '\b(192\.168|10\.[0-9]+|172\.(1[6-9]|2[0-9]|3[01]))\.[0-9]+\.[0-9]+\b'
[ $found = 0 ] && echo "Nothing private found."
exit $found
