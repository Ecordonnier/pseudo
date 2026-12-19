#!/bin/bash
#
# SPDX-License-Identifier: LGPL-2.1-only
#
# The C helper checks the database effect; this wrapper additionally
# fails when the client prints "couldn't allocate absolute path" errors,
# which is how the empty-path regression shows up.

stderr=`./test/test-at-empty-path 2>&1`
rc=$?
if [ $rc -ne 0 ]; then
    echo "$stderr"
    exit $rc
fi
case "$stderr" in
*"couldn't allocate absolute path"*)
    echo "unexpected client error:"
    echo "$stderr"
    exit 2
;;
esac
