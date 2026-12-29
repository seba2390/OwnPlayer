#!/usr/bin/env bash
# Releases a version in one step: sets the version, dates the changelog section, commits, pushes,
# opens a pull request into main and turns on auto-merge. GitHub does the rest (merge once the
# required checks pass, then tag-release.yml and release.yml), so nothing has to be watched.
#
#   script/release.sh 0.8.0              # from the branch with the changes
#   script/release.sh 0.8.0 --dry-run    # check everything, change and push nothing
#
# It runs the type check and the linter first, which are quick; the tests run in the pull request's
# CI. --skip-checks leaves those two out. Running it again after a failure goes on where it stopped.
set -euo pipefail

usage="usage: script/release.sh <version> [--dry-run] [--skip-checks]"
die() { echo "release.sh: $*" >&2; exit 1; }
step() { echo "==> $*"; }

version="" dry_run="" skip_checks=""
while (($#)); do
  case $1 in
    --dry-run) dry_run=1 ;;
    --skip-checks) skip_checks=1 ;;
    -*) die "$usage" ;;
    *) [[ -z "$version" ]] || die "$usage"; version=$1 ;;
  esac
  shift
done
[[ "$version" =~ ^[0-9]+\.[0-9]+\.[0-9]+$ ]] || die "$usage"
tag="v$version"
cd "$(dirname "$0")/.."

step "Checking that $version can be released"
tools=(git python3)
[[ -n "$dry_run" ]] || tools+=(gh)
[[ -n "$skip_checks" ]] || tools+=(blood)
for tool in "${tools[@]}"; do
  command -v "$tool" >/dev/null || die "$tool is not installed"
done
[[ -z "$(git status --porcelain)" ]] || die "there are uncommitted changes: commit them first"
branch="$(git symbolic-ref --short -q HEAD)" || die "not on a branch"
[[ -n "$dry_run" ]] || gh auth status >/dev/null 2>&1 || die "gh is not signed in (gh auth login)"
git fetch -q --tags origin main
[[ -z "$(git tag --list "$tag")" ]] || die "$tag is already released"
git merge-base --is-ancestor origin/main HEAD ||
  die "$branch is behind main: merge origin/main first"

# Anything that fails before the commit leaves the files as they were.
files=(CHANGELOG.md package.blood app/settings/about.blood)
restore() { git checkout -q -- "${files[@]}"; }
trap restore EXIT

step "Setting the version and dating the changelog section"
python3 - "$version" <<'PY'
import datetime, re, sys

version = sys.argv[1]


def die(message):
    sys.exit(f"release.sh: {message}")


for path, line in (
    ("package.blood", r'^( *version: ")[^"]*"'),
    ("app/settings/about.blood", r'^(pub const VERSION: str = ")[^"]*"'),
):
    source = open(path, encoding="utf-8").read()
    source, found = re.subn(line, rf'\g<1>{version}"', source, count=1, flags=re.M)
    if not found:
        die(f"{path} has no version")
    open(path, "w", encoding="utf-8").write(source)

text = open("CHANGELOG.md", encoding="utf-8").read()
unreleased = re.search(r"^## \[Unreleased\]\n(.*?)(?=^## \[)", text, re.M | re.S)
if not unreleased:
    die("CHANGELOG.md: there is no Unreleased section before a released one")
changes = unreleased.group(1).strip()
if re.search(rf"^## \[{re.escape(version)}\]", text, re.M):
    if changes:
        die(f"CHANGELOG.md: move what is under Unreleased to the {version} section")
else:
    if not changes:
        die("CHANGELOG.md: nothing is under Unreleased: describe what changed first")
    heading = f"## [Unreleased]\n\n## [{version}] - {datetime.date.today().isoformat()}\n"
    text = text.replace("## [Unreleased]\n", heading, 1)
    open("CHANGELOG.md", "w", encoding="utf-8").write(text)
PY
[[ "$(script/release-tag.sh)" == "$tag" ]] || die "tag-release.yml would not release $tag"
changes="$(script/release-notes.sh "$version" | sed "1,/^## What's new in /d")"

if [[ -z "$skip_checks" ]]; then
  step "Running the type check and the linter (the tests run in the pull request's CI)"
  blood check
  blood lint
fi

if [[ -n "$dry_run" ]]; then
  git --no-pager diff --stat -- "${files[@]}"
  echo "$changes"
  step "$version can be released from $branch (dry run: nothing was changed or pushed)"
  exit 0
fi

if [[ "$branch" == main ]]; then
  git switch -q -c "$version"
  branch=$version
fi
if ! git diff --quiet -- "${files[@]}"; then
  step "Committing"
  git commit -q -m "Version $version" -- "${files[@]}"
fi
trap - EXIT

step "Pushing $branch"
git push -q -u origin "$branch"

body="## What and why

**Merging this publishes $version** (\`tag-release.yml\`).

$changes"
url="$(gh pr list --head "$branch" --base main --state open --json url --jq '.[0].url // ""')"
if [[ -z "$url" ]]; then
  step "Opening a pull request"
  url="$(gh pr create --base main --head "$branch" --title "Version $version" --body "$body" | tail -n 1)"
else
  step "Updating the pull request's description"
  gh pr edit "$url" --body "$body" >/dev/null
fi

if [[ "$(gh pr view "$url" --json isDraft --jq .isDraft)" == true ]]; then
  step "Marking the pull request ready for review"
  gh pr ready "$url" >/dev/null
fi

step "Turning on auto-merge"
gh pr merge "$url" --auto --merge

cat <<DONE

$url
merges by itself once the required checks pass. Then GitHub tags $tag, builds the downloads,
publishes the release and updates the Homebrew cask. Nothing else needs to be run. If a required
check fails, nothing is released: push a fix to $branch.
DONE
