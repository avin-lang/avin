#!/usr/bin/env zsh
# Runs a command on Linux, over a copy of this worktree:
#
#   scripts/linux/run.zsh <command> [<argument>...]
#
# The command runs in a container of the image `Dockerfile` beside this script describes, from the
# copy's root, and its exit status is this script's. The copy is every file git tracks or would add,
# with the `parsing` checkout the compiler builds from beside it; it dies with the container, so
# nothing the command writes reaches this tree. What is to be kept between runs goes under `/cache`,
# a volume of Linux's own, where the caches of Sysl and of Avin already are.
#
# The virtual machine is the colima profile `avin`, which is started for the command and stopped after
# it, unless another run of this script is still using it, so it holds memory only while a command
# runs.
#
# AVIN_LINUX_CONTEXT names docker's context where another engine is to be used, which is then neither
# started nor stopped; AVIN_LINUX_MEMORY the most memory the container may use before it swaps
# (`5500m`); and AVIN_LINUX_LIFETIME the seconds after which it ends by itself should this script be
# killed (`14400`).

set -eu
setopt pipefail
zmodload zsh/system

if (( $# == 0 )); then
    print -u2 "usage: scripts/linux/run.zsh <command> [<argument>...]"
    exit 2
fi

here=${0:A:h}
root=${here:h:h}
parsing=${root:h:h}/sysl-lang/parsing
image=avin-linux
name=avin-linux-$$
engine=(docker --context ${AVIN_LINUX_CONTEXT:-colima-avin})
# One file for each run using the virtual machine, named by its process.
users=${TMPDIR:-/tmp}/avin-linux-machine

if [[ ! -d $parsing ]]; then
    print -u2 "run.zsh: no checkout of sysl-lang/parsing at $parsing"
    exit 1
fi

# The files of the checkout $1 as a tar whose names begin with $2, less those deleted and not yet
# committed.
sources() {
    git -C $1 ls-files -z --cached --others --exclude-standard |
        while IFS= read -r -d '' file; do
            [[ -e $1/$file || -L $1/$file ]] && print -rn -- "$file"$'\0'
        done |
        COPYFILE_DISABLE=1 tar -C $1 --null -T - --no-recursion --no-xattrs -s "|^|$2/|" -cf -
}

# Runs `$@` while no other run of this script starts or stops the virtual machine.
alone() {
    local held
    mkdir -p $users
    : >> $users/lock
    zsystem flock -f held $users/lock
    "$@"
    zsystem flock -u $held
}

start_machine() {
    : > $users/$$
    colima start --profile avin --activate=false --arch aarch64 --cpu 4 --memory 6 --disk 30 --mount none >&2
    # Building the compiler takes more memory at its peak than the machine has, so it swaps to a file
    # of its own.
    colima ssh --profile avin -- sudo sh -c '
        grep -q "^/swap " /proc/swaps && exit 0
        [ -e /swap ] || { fallocate -l 6G /swap && chmod 600 /swap && mkswap /swap; }
        swapon /swap' >&2
}

stop_machine() {
    local user
    rm -f $users/$$
    for user in $users/<->(N:t); do
        kill -0 $user 2>/dev/null && return 0
        rm -f $users/$user
    done
    colima stop --profile avin >&2 || true
}

cleanup() {
    $engine rm --force $name >/dev/null 2>&1 || true
    if [[ -z ${AVIN_LINUX_CONTEXT:-} ]]; then alone stop_machine; fi
}
trap cleanup EXIT
trap 'exit 129' HUP
trap 'exit 130' INT
trap 'exit 143' TERM

if [[ -z ${AVIN_LINUX_CONTEXT:-} ]]; then alone start_machine; fi
$engine build --quiet --tag $image $here >/dev/null

$engine run --detach --rm --init --name $name --memory ${AVIN_LINUX_MEMORY:-5500m} --memory-swap -1 \
    --volume avin-linux-cache:/cache $image sleep ${AVIN_LINUX_LIFETIME:-14400} >/dev/null
sources $root avin-lang/avin | $engine exec --interactive $name tar -xf - -C /work
sources $parsing sysl-lang/parsing | $engine exec --interactive $name tar -xf - -C /work

result=0
$engine exec --workdir /work/avin-lang/avin $name "$@" || result=$?
exit $result
