#!/bin/bash

set -e

local file_path="das-cli/src/settings/config.py"

function collect_das_toolbox_inputs() {
    package_workflow_inputs='{}'
    package_workflow_inputs=$(jq -nc --argjson current "$package_workflow_inputs" --arg version "$new_package_version" '$current + {version:$version}')
}

if [ -f "$file_path" ]; then
    sed_inplace "s/^VERSION = .*/VERSION = '$new_package_version'/g" "$file_path"
fi

collect_das_toolbox_inputs
