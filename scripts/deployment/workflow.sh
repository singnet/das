#!/bin/bash

set -e

# PATHS
workdir=$(pwd)

source "$workdir/scripts/deployment/utils.sh"

# GLOBAL VARIABLES
required_commands=(git jq gh)

function trigger_workflow() {
    local inputs="$1"
    local repository_owner="$2"
    local repository_name="$3"
    local repository_workflow="$4"
    local repository_ref="$5"
    local payload=""

    if [ "$inputs" = "{}" ] || [ -z "$inputs" ]; then
        payload=$(jq -nc --arg ref "$repository_ref" '{ref:$ref}')
    else
        payload=$(jq -nc --arg ref "$repository_ref" --argjson inputs "$inputs" '{ref:$ref, inputs:$inputs}')
    fi

    if gh api --method POST \
        -H "Accept: application/vnd.github+json" \
        "/repos/${repository_owner}/${repository_name}/actions/workflows/${repository_workflow}/dispatches" \
        --input - <<<"$payload" >/dev/null; then
        print "Workflow dispatch initiated successfully."
    else
        print "Failed to trigger workflow."
        return 1
    fi
}

function monitor_workflow_status() {
    local repository_owner="$1"
    local repository_name="$2"
    local repository_workflow="$3"

    local max_retries=30
    local retry_count=0

    print "Monitoring workflow execution status..."

    while [[ $retry_count -lt $max_retries ]]; do
        sleep 10

        local status_response
        status_response=$(gh api \
            -H "Accept: application/vnd.github+json" \
            "/repos/${repository_owner}/${repository_name}/actions/workflows/${repository_workflow}/runs?event=workflow_dispatch")

        local repository_workflow_path=".github/workflows/$repository_workflow"

        local status=$(echo "${status_response}" | jq -r '.workflow_runs[] | select(.path == "'"${repository_workflow_path}"'") | .conclusion' | head -n 1)

        if [[ -n "${status}" ]]; then
            case "${status}" in
            "success")
                print ":green:Workflow completed successfully.:/green:"
                return 0
                ;;
            "failure")
                print ":red:Workflow failed.:red:"
                return 1
                ;;
            "cancelled")
                print ":red:Workflow cancelled.:red:"
                return 1
                ;;
            *)
                print "Workflow is currently running for :green:${repository_name}:/green:. Please wait..."
                ;;
            esac
        else
            print "Waiting for the workflow to start..."
        fi

        ((retry_count++))
    done

    if [[ $retry_count -eq $max_retries ]]; then
        print ":red:Workflow did not complete in the expected time.:/red:"
        return 1
    fi
}

function trigger_package_workflow() {
    local package_name="$1"
    local workflow_inputs="$2"
    local repository_owner="$3"
    local repository_name="$4"
    local repository_workflow="$5"
    local repository_ref="$6"

    if trigger_workflow "$workflow_inputs" "$repository_owner" "$repository_name" "$repository_workflow" "$repository_ref"; then
        monitor_workflow "$package_name" "$repository_owner" "$repository_name" "$repository_workflow"
    else
        handle_workflow_trigger_failure "$package_name"
    fi
}

function monitor_workflow() {
    local package_name="$1"
    local repository_owner="$2"
    local repository_name="$3"
    local repository_workflow="$4"

    if ! monitor_workflow_status "$repository_owner" "$repository_name" "$repository_workflow"; then
        handle_workflow_failure "$package_name"
    fi
}

function handle_workflow_trigger_failure() {
    local package_name="$1"

    if boolean_prompt "The workflow could not be triggered. Do you want to continue? You can trigger it manually and then continue by typing 'yes', or exit by typing 'no'. Continue? [yes/no]: "; then
        print "Continuing after manual intervention..."
    else
        print ":yellow:Exiting as requested.:/yellow:"
        exit 0
    fi
}

function handle_workflow_failure() {
    local package_name="$1"

    if boolean_prompt "Something went wrong and the workflow failed... You need to monitor it manually at GitHub page. Once it finishes, you can type 'yes' to continue or 'no' to not continue and exit now. Continue? [yes/no]: "; then
        print ":yellow:Continuing after manual verification...:/yellow:"
    else
        print ":yellow:Exiting as requested.:/yellow:"
        exit 0
    fi
}