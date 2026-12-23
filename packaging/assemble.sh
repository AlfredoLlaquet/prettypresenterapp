#!/bin/bash
# This step runs on a GitHub release machine after the package checks.
set -euo pipefail
test "$GITHUB_REPOSITORY" = AlfredoLlaquet/prettymusicpresenterapp
test "$GITHUB_EVENT_NAME" = workflow_dispatch
version=0.1.0
tag=v$version
base=PrettyMusicPresenter-$version
repo="repos/$GITHUB_REPOSITORY"
dest="$RUNNER_TEMP/verified"
mkdir "$dest"
for platform in openbsd freebsd debian windows-x64 macos-arm64 macos-x86_64; do
    case "$platform" in
        openbsd) suffix=openbsd-8.0-amd64.tar.gz; script=unix-release.sh ;;
        freebsd) suffix=freebsd-15-amd64.tar.gz; script=unix-release.sh ;;
        debian) suffix=debian-13-amd64.tar.gz; script=unix-release.sh ;;
        windows-*) suffix=windows-x64.zip; script=windows.ps1 ;;
        macos-*) suffix="$platform.dmg"; script=mac.sh ;;
    esac
    file="$base-$suffix"
    found=no
    for run in "$GITHUB_RUN_ID" $EARLIER_RUNS; do
        [[ "$run" =~ ^[0-9]+$ ]]
        data=$(gh api "$repo/actions/runs/$run")
        jq -e --arg repo "$GITHUB_REPOSITORY" '.head_repository.full_name == $repo and .event == "workflow_dispatch" and .path == ".github/workflows/release.yml"' <<<"$data" >/dev/null
        sha=$(jq -r '.head_sha' <<<"$data")
        if ! git merge-base --is-ancestor "$sha" "$GITHUB_SHA"; then continue; fi
        if ! git diff --quiet "$sha" "$GITHUB_SHA" -- src assets extension CMakeLists.txt prettymusicpresenter.pro tests docs LICENSE README.md "packaging/$script" packaging/Info.plist.in packaging/presenter.rc packaging/prettymusicpresenter.desktop; then continue; fi
        entry=$(gh api "$repo/actions/runs/$run/artifacts?per_page=100" --jq ".artifacts[] | select(.name == \"files-$platform\" and .expired == false) | [.id,.digest] | @tsv" | head -1)
        if [[ -z "$entry" ]]; then continue; fi
        read -r id digest <<<"$entry"
        echo "Checking $file from run $run at $sha."
        gh api "$repo/actions/artifacts/$id/zip" > "$RUNNER_TEMP/package.zip"
        echo "${digest#sha256:}  $RUNNER_TEMP/package.zip" | sha256sum -c -
        unzip -p "$RUNNER_TEMP/package.zip" "$file" > "$dest/$file"
        test -s "$dest/$file"
        found=yes
        break
    done
    if [[ $found != yes ]]; then echo "Missing a verified $file for this revision."; exit 1; fi
done
node extension/test.mjs
git archive --prefix="$base/" --format=tar.gz "$GITHUB_SHA" > "$dest/$base-source.tar.gz"
cd "$dest"
sha256sum PrettyMusicPresenter-* > SHA256SUMS
sha256sum -c SHA256SUMS
export GH_REPO="$GITHUB_REPOSITORY"
read_draft() {
    gh api "$repo/releases?per_page=100" --jq ".[] | select(.tag_name == \"$tag\")"
}
draft=$(read_draft)
if [[ -z "$draft" ]]; then
    gh release create "$tag" ./* --draft --target "$GITHUB_SHA" --title "Pretty Music Presenter™ $version" \
        --notes "Follow a music player, arrange a floating panel, search your listening history and keep an optional local music encyclopedia. The guide includes installation instructions and details about the optional YouTube Music extension. See https://github.com/$GITHUB_REPOSITORY/blob/$GITHUB_SHA/README.md"
    draft=$(read_draft)
fi
test -n "$draft"
jq -e --arg sha "$GITHUB_SHA" '.draft and .target_commitish == $sha and (.assets | length == 8)' <<<"$draft" >/dev/null
check_downloads() {
    local data=$1
    while IFS=$'\t' read -r filename digest; do
        test -f "$filename"
        echo "${digest#sha256:}  $filename" | sha256sum -c -
    done < <(jq -r '.assets[] | [.name,.digest] | @tsv' <<<"$data")
}
check_downloads "$draft"
if [[ $PUBLISH == true ]]; then
    gh release edit "$tag" --draft=false --latest
    published=$(gh api "$repo/releases/tags/$tag")
    jq -e '.immutable and (.draft == false) and (.assets | length == 8)' <<<"$published"
    check_downloads "$published"
    test "$(gh api "$repo/commits/$tag" --jq .sha)" = "$GITHUB_SHA"
    mkdir downloads
    gh release download "$tag" --dir downloads
    cmp SHA256SUMS downloads/SHA256SUMS
    (cd downloads && sha256sum -c SHA256SUMS)
fi
