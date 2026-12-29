#!/bin/sh
# Sets what script/release.sh needs on GitHub: auto-merge, and a main that only takes pull requests
# whose CI and size checks passed. Needs gh, signed in as the owner. Running it again changes nothing.
set -eu
repo=seba2390/OwnPlayer
ruleset=$(gh api "repos/$repo/rulesets" --jq '.[] | select(.name == "Protect main") | .id')
[ -n "$ruleset" ] || { echo "There is no ruleset \"Protect main\"" >&2; exit 1; }
gh api -X PUT "repos/$repo/rulesets/$ruleset" --input - --jq '"Protect main: " + ([.rules[].type] | join(", "))' <<'JSON'
{"name":"Protect main","target":"branch","enforcement":"active","bypass_actors":[],"conditions":{"ref_name":{"include":["~DEFAULT_BRANCH"],"exclude":[]}},
"rules":[{"type":"deletion"},{"type":"non_fast_forward"},
{"type":"pull_request","parameters":{"required_approving_review_count":0,"dismiss_stale_reviews_on_push":false,"require_code_owner_review":false,"require_last_push_approval":false,"required_review_thread_resolution":false}},
{"type":"required_status_checks","parameters":{"strict_required_status_checks_policy":false,"do_not_enforce_on_create":false,"required_status_checks":[{"context":"check + lint + test (ubuntu-24.04)","integration_id":15368},{"context":"check + lint + test (macos-15)","integration_id":15368},{"context":"size","integration_id":15368}]}}]}
JSON
gh api -X PATCH "repos/$repo" -F allow_auto_merge=true --jq '"Auto-merge: \(.allow_auto_merge)"'
