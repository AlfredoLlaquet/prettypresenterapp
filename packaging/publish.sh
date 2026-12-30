#!/usr/bin/env bash
# All writers to GitHub run after the native test jobs return successfully.
set -euo pipefail
cd dist
cp -- "$BUNDLE" PrettyPresenter-build.sigstore.json
installers=(*.pkg *.tgz *.flatpak *.dmg *.exe *.tar.xz)
test "${#installers[@]}" -eq 7
for asset in "${installers[@]}" SHA256SUMS; do
    gh attestation verify "$asset" --repo "$GH_REPO" --bundle PrettyPresenter-build.sigstore.json
done
sha256sum --check SHA256SUMS
commit=$(git rev-parse HEAD)
check_release_ref() {
    if [[ $GITHUB_REF == refs/heads/* ]]; then
        local tip
        tip=$(gh api "repos/$GH_REPO/git/ref/heads/development" --jq .object.sha)
        git fetch --no-tags origin "$tip"
        if git merge-base --is-ancestor "$commit" "$tip" && git -C "$GITHUB_WORKSPACE" diff --quiet "$commit" "$tip" -- . ':!BETTER_AGENTS.md'; then return 0; fi
        if [[ $tip != "$commit" ]]; then
            echo "::error::The source files have changed since this build started."
            return 1
        fi
    fi
}
check_release_ref
release_info=$(gh api --paginate "repos/$GH_REPO/releases?per_page=100" |
    jq -cs --arg tag "$TAG" '[.[][] | select(.tag_name == $tag)][0] // empty')
if [[ -z $release_info ]]; then
    notes=$(mktemp)
    cat > "$notes" <<END
## Pretty Presenter™ 0.4.0

Choose **Detailed banner** to see all the information in Detailed at 920 × 190 pixels. Artist totals now count plays across the artist’s entire history. The player settings stay in place as songs change.

The app shows synchronization progress when you start or quit. It waits for the drive to confirm uploads before closing. If synchronization fails, the app explains what happened and keeps your saved changes locally.

Choose either MusicBrainz or an AI provider. Busy MusicBrainz searches resume automatically. The encyclopedia identifies the source of your API key, and the panel shows progress or an error when an AI service looks up a missing biography.

**Upgrading?** [Read the update instructions](https://github.com/$GH_REPO/blob/$TAG/README.md#update) and reload the YouTube Music extension for player-supplied years. Keep your existing Google Drive and Proton Drive connections.

## Downloads

Choose a system in the [installation table](https://github.com/$GH_REPO/blob/$TAG/README.md#install). The two FreeBSD packages cover 14.x and 15.x. OpenBSD uses a native package, Linux uses Flatpak, and the Mac disk image works on Intel and Apple silicon. The Windows installer sets up the app for your account.

[Verify the download](https://github.com/$GH_REPO/blob/$TAG/README.md#verify-a-download) with the checksum list and signed build record below. The [source archive](https://github.com/$GH_REPO/releases/download/$TAG/prettypresenter-0.4.0.tar.xz) includes the browser extension and packaging tools.
END
    gh release create "$TAG" --draft --target "$commit" --title "Pretty Presenter™ ${TAG#v}" --notes-file "$notes"
    release_info=$(gh release view "$TAG" --json databaseId,isDraft,targetCommitish |
        jq '{id:.databaseId, draft:.isDraft, target_commitish:.targetCommitish}')
fi
if [[ $(jq -r '.draft' <<< "$release_info") != true ]]; then
    echo "::error::$TAG has already been published. A new release requires a new version."
    exit 1
fi
[[ $(jq -r '.target_commitish' <<< "$release_info") = "$commit" ]]
release_id=$(jq -r '.id' <<< "$release_info")
# A retry can replace only generated assets in an unpublished draft for this commit.
gh release upload "$TAG" ./* --clobber
remote=$(gh api --paginate "repos/$GH_REPO/releases/$release_id/assets?per_page=100" |
    jq -scr '.[][] | [.name,.digest] | @tsv' | sort)
local_assets=$(for file in *; do
    digest=$(sha256sum "$file" | cut -d ' ' -f 1)
    printf '%s\tsha256:%s\n' "$file" "$digest"
done | sort)
if [[ $remote != "$local_assets" ]]; then
    echo "::error::Draft assets differ from the verified local files."
    exit 1
fi
check_release_ref
if [[ $PUBLISH != true ]]; then
    echo "The draft is ready for review."
    exit 0
fi
gh release edit "$TAG" --draft=false --latest
# Immutable releases have a second, GitHub-generated release attestation.
# It can take a moment to appear after the draft becomes public.
verified=false
for delay in 2 4 8 16 30 30; do
    if gh release verify "$TAG"; then verified=true; break; fi
    sleep "$delay"
done
if [[ $verified != true ]]; then
    echo "::error::The release was published but GitHub could not verify its immutable release record."
    exit 1
fi
for asset in *; do gh release verify-asset "$TAG" "$asset"; done
status=$(gh release view "$TAG" --json url,isDraft,isImmutable)
echo "$status"
jq -e '.isDraft == false and .isImmutable == true' <<< "$status"
test "$(gh api "repos/$GH_REPO/commits/$TAG" --jq .sha)" = "$commit"
# Check the files a reader actually receives, in a directory separate from the build.
downloads=$(mktemp -d)
trap 'rm -rf "$downloads"' EXIT
gh release download "$TAG" --dir "$downloads"
for asset in *; do cmp "$asset" "$downloads/$asset"; done
(cd "$downloads" && sha256sum --check SHA256SUMS)
wc -c -- *
cat SHA256SUMS
