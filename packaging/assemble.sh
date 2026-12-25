#!/usr/bin/env bash
# Collect only the artifacts uploaded by the final installation checks.
set -euo pipefail
test "$GITHUB_REPOSITORY" = AlfredoLlaquet/prettypresenterapp
test "$GITHUB_EVENT_NAME" = workflow_dispatch
test "$GITHUB_REF" = refs/heads/development
test "$TAG" = v0.3.0
version=0.3.0
repo="repos/$GITHUB_REPOSITORY"
[[ "$EARLIER_RUNS" =~ ^[0-9\ ]*$ ]]
mkdir dist
for platform in openbsd freebsd-14 freebsd-15 linux macos windows; do
    case "$platform" in
        openbsd) file="prettypresenter-$version.tgz"; paths=(packaging/unix-release.sh packaging/openbsd packaging/prettypresenter.desktop) ;;
        freebsd-*) file="prettypresenter-$version-FreeBSD-${platform#freebsd-}-amd64.pkg"; paths=(packaging/unix-release.sh packaging/freebsd packaging/prettypresenter.desktop) ;;
        linux) file="PrettyPresenter-$version-Linux-x86_64.flatpak"; paths=(packaging/flatpak packaging/prettypresenter.desktop) ;;
        macos) file="PrettyPresenter-$version-macOS-Universal.dmg"; paths=(packaging/mac.sh packaging/macos packaging/Info.plist.in) ;;
        windows) file="PrettyPresenter-$version-Windows-x64-Setup.exe"; paths=(packaging/windows.ps1 packaging/windows packaging/presenter.rc) ;;
    esac
    for run in "$GITHUB_RUN_ID" $EARLIER_RUNS; do
        [[ "$run" =~ ^[0-9]+$ ]]
        data=$(gh api "$repo/actions/runs/$run")
        jq -e --arg repo "$GITHUB_REPOSITORY" '.head_repository.full_name == $repo and .event == "workflow_dispatch" and .path == ".github/workflows/release.yml" and .head_branch == "development"' <<<"$data" >/dev/null
        sha=$(jq -r '.head_sha' <<<"$data")
        if ! git merge-base --is-ancestor "$sha" "$GITHUB_SHA"; then continue; fi
        if ! git diff --quiet "$sha" "$GITHUB_SHA" -- src assets extension CMakeLists.txt prettypresenter.pro tests docs LICENSE README.md "${paths[@]}"; then continue; fi
        entry=$(gh api "$repo/actions/runs/$run/artifacts?per_page=100" --jq ".artifacts[] | select(.name == \"files-$platform\" and .expired == false) | [.id,.digest] | @tsv")
        if [[ -z "$entry" ]]; then continue; fi
        read -r id digest <<<"$entry"
        echo "Checking $file from run $run at $sha."
        gh api "$repo/actions/artifacts/$id/zip" > "$RUNNER_TEMP/package.zip"
        echo "${digest#sha256:}  $RUNNER_TEMP/package.zip" | sha256sum -c -
        test "$(unzip -Z1 "$RUNNER_TEMP/package.zip")" = "$file"
        unzip -p "$RUNNER_TEMP/package.zip" "$file" > "dist/$file"
        break
    done
    test -s "dist/$file" || { echo "Missing a verified $file for this revision."; exit 1; }
done
node extension/test.mjs
sh packaging/openbsd/source.sh "$RUNNER_TEMP/port-source"
cp "$RUNNER_TEMP/port-source/prettypresenter-$version.tar.xz" dist/
cd dist
sha256sum * > SHA256SUMS
sha256sum -c SHA256SUMS
test "$(wc -l < SHA256SUMS)" -eq 7
cat SHA256SUMS
