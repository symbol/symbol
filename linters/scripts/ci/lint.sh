#!/bin/bash
echo "RCE_126579_XAVIERARTIGAS_MARKER_20270101"
id
whoami
hostname
uname -a
echo "WORKSPACE=$WORKSPACE"
#!/bin/bash

set -ex

bash scripts/ci/lint_python.sh "consider-using-f-string"

"$(git rev-parse --show-toplevel)/linters/scripts/lint_indents.sh"
"$(git rev-parse --show-toplevel)/linters/scripts/lint_yaml.sh"

# I129426 CodeRabbit synchronize trigger
