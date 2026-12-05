#!/usr/bin/env bash
set -euo pipefail

UPSTREAM_URL="${1:-https://github.com/black-sliver/PopTracker.git}"
UPSTREAM_BRANCH="${2:-master}"
MARKER=".github/wasm-upstream-sync.txt"

git config user.name "github-actions[bot]"
git config user.email "41898282+github-actions[bot]@users.noreply.github.com"

if ! git remote get-url upstream >/dev/null 2>&1; then
	git remote add upstream "$UPSTREAM_URL"
else
	git remote set-url upstream "$UPSTREAM_URL"
fi
git fetch upstream "$UPSTREAM_BRANCH" --prune

UPSTREAM_SHA=$(git rev-parse "upstream/$UPSTREAM_BRANCH")
BASE_SHA=$(git rev-parse HEAD)
BASELINE=""
if [[ -f "$MARKER" ]]; then
	BASELINE=$(cat "$MARKER")
fi

updated=false
candidate_sha="$BASE_SHA"
conflict=false
conflicts=""

# Count commits since the last successful synchronization.  Fall back to the
# merge base/current fork head if this checkout has no marker or a force-push
# has made the marker unreachable.
if [[ -n "$BASELINE" ]] && git rev-parse --verify "$BASELINE^{commit}" >/dev/null 2>&1 \
   && git merge-base --is-ancestor "$BASELINE" "$UPSTREAM_SHA"; then
	NEW_COMMITS=$(git rev-list --count "$BASELINE".."$UPSTREAM_SHA")
	if [[ "$NEW_COMMITS" -gt 0 ]]; then
		echo "Upstream commits since last sync: $NEW_COMMITS"
		git log --reverse --oneline "$BASELINE".."$UPSTREAM_SHA"
	fi
else
	NEW_COMMITS=$(git rev-list --count HEAD.."$UPSTREAM_SHA" 2>/dev/null || echo 1)
fi

if [[ "$NEW_COMMITS" -eq 0 ]]; then
	echo "Fork is already synchronized with upstream/$UPSTREAM_BRANCH at $UPSTREAM_SHA"
else
	echo "Merging upstream/$UPSTREAM_BRANCH at $UPSTREAM_SHA"

	set +e
	if git merge-base HEAD "$UPSTREAM_SHA" >/dev/null 2>&1; then
		git merge --no-edit --no-ff "$UPSTREAM_SHA" -m "Sync with upstream/$UPSTREAM_BRANCH ($UPSTREAM_SHA)"
	else
		git merge --allow-unrelated-histories --no-edit --no-ff "$UPSTREAM_SHA" -m "Sync with upstream/$UPSTREAM_BRANCH ($UPSTREAM_SHA)"
	fi
	merge_status=$?
	set -e

	if [[ $merge_status -ne 0 ]]; then
		conflict=true
		conflicts=$(git diff --name-only --diff-filter=U | paste -sd ' ' - || true)
		echo "Automatic upstream merge stopped on conflicts: ${conflicts:-unknown}"
		git merge --abort >/dev/null 2>&1 || true
	else
		# WASM fork infrastructure is maintained locally and must not be
		# overwritten by upstream native-build or web-workflow files.
		protected_paths=(
			meson.build
			meson_options.txt
			src/meson.build
			lib/meson.build
			web
			emscripten.ini
			.github/workflows/wasm-pages.yml
			.github/scripts/sync-upstream.sh
		)
		for protected_path in "${protected_paths[@]}"; do
			if git cat-file -e "$BASE_SHA:$protected_path" 2>/dev/null; then
				git restore --source="$BASE_SHA" --staged --worktree -- "$protected_path"
			elif [[ -e "$protected_path" || -d "$protected_path" ]]; then
				git rm -r --ignore-unmatch -- "$protected_path"
			fi
		done

		printf '%s\n' "$UPSTREAM_SHA" > "$MARKER"
		git add "$MARKER"
		for protected_path in "${protected_paths[@]}"; do
			git add -A -- "$protected_path" 2>/dev/null || true
		done
		git add -A
		git submodule update --init --recursive
		git add -A
		git diff --cached --quiet || git commit --amend --no-edit

		updated=true
		candidate_sha=$(git rev-parse HEAD)
		echo "Created verified-build candidate $candidate_sha"
	fi
fi

if [[ -n "${GITHUB_OUTPUT:-}" ]]; then
	{
		echo "updated=$updated"
		echo "candidate=$candidate_sha"
		echo "conflict=$conflict"
		echo "conflicts=$conflicts"
		echo "upstream_sha=$UPSTREAM_SHA"
	} >> "$GITHUB_OUTPUT"
fi

echo "UPDATED=$updated"
echo "CANDIDATE=$candidate_sha"
echo "CONFLICT=$conflict"
echo "CONFLICTS=$conflicts"
