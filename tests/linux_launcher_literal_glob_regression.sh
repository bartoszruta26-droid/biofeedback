#!/usr/bin/env bash
# Verify launcher arguments with a stand-in program; do not invoke Biofeedback.
set -euo pipefail
root="$(cd -- "$(dirname -- "${BASH_SOURCE[0]}")/.." && pwd -P)"
tmp="$(mktemp -d)"
trap 'rm -rf -- "$tmp"' EXIT
mkdir "$tmp/bundle" "$tmp/caller"
cp -- "$root/packaging/linux/run.sh" "$tmp/bundle/run.sh"
cat > "$tmp/bundle/biofeedback" <<'STUB'
#!/usr/bin/env bash
printf '%s\0' "$PWD" "$@"
STUB
chmod +x "$tmp/bundle/run.sh" "$tmp/bundle/biofeedback"
touch "$tmp/bundle/one.txt" "$tmp/bundle/two.txt" "$tmp/bundle/two.pl"
# These strings would expand to actual names if the launcher stopped quoting.
args=('*.txt' 'two.*' '[ot]*.txt' '--' '' $'pierwszy\ndrugi\n' $'powrót\rwiersza' '  próba z odstępem  ')
printf '%s\0' "$(cd -- "$tmp/bundle" && pwd -P)" "${args[@]}" > "$tmp/expected"

(
    cd -- "$tmp/bundle"
    bash run.sh "${args[@]}"
) > "$tmp/bare"
cmp "$tmp/expected" "$tmp/bare"

(
    cd -- "$tmp/caller"
    PATH="$tmp/bundle:$PATH" run.sh "${args[@]}"
) > "$tmp/from-path"
cmp "$tmp/expected" "$tmp/from-path"
echo 'The bundled programme receives literal patterns, options, empty and multiline arguments via Bash and PATH.'
