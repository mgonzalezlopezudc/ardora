#!/usr/bin/env bash
# Publish only the reviewed HTML tree, without switching the source checkout.
set -euo pipefail

site=$PWD/out/docs
for file in index.html searchindex.js ned/index.html cpp/annotated.html; do
    if [[ ! -s "$site/$file" ]]; then
        echo "Missing out/docs/$file. Run make docs first." >&2
        exit 1
    fi
done

branch=refs/heads/gh-pages
remote=$(git ls-remote origin "$branch")
parent=()
if [[ -n "$remote" ]]; then
    git fetch --no-tags origin "$branch"
    parent=(-p "$(git rev-parse FETCH_HEAD)")
fi

# An empty index drops obsolete pages and keeps staged source edits private.
temp=$(mktemp -d)
trap 'rm -rf "$temp"' EXIT
export GIT_INDEX_FILE="$temp/index"
git --work-tree="$site" add -f --all -- .
git update-index --add --cacheinfo "100644,$(git hash-object -w --stdin </dev/null),.nojekyll"
tree=$(git write-tree)
if [[ -n "$remote" && "$tree" == "$(git rev-parse 'FETCH_HEAD^{tree}')" ]]; then
    echo "GitHub Pages is already up to date."
    exit 0
fi
commit=$(git commit-tree "$tree" "${parent[@]}" -m "Publish ARDORA documentation")
git push origin "$commit:$branch"
