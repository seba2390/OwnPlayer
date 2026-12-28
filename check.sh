#!/bin/sh
# Everything that has to pass before a change goes in. The tests start no sound device.
set -eu
cd "$(dirname "$0")"
blood check
blood lint
blood test
