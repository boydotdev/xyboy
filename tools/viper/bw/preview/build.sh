#!/bin/sh
# Assembles the Shard storm preview (the spec's float reference beside round 3's study 04) into one
# offline HTML file:   sh tools/viper/bw/preview/build.sh /tmp/viper-shard-storm.html
# Keep the output out of the checkout.
set -e
out="${1:?usage: build.sh OUT.html}"
cd "$(dirname "$0")"
sed -e 's#<h1>Kaleido,<br><span>ten ways.</span></h1>#<h1>Shard storm,<br><span>as built.</span></h1>#' head.html > "$out.head"
cat "$out.head" model.js d1.js d2.js dspec.js page.js | python3 -c "
import sys; s = sys.stdin.read()
s = s.replace('const instances = [];', '''const instances = [];
DESIGNS.splice(0, DESIGNS.length, DESIGNS.find(d => d.name == 'Shard storm' && d.tag.startsWith('THE PICK')),
  Object.assign({}, DESIGNS.find(d => d.name == 'Shard storm' && !d.tag.startsWith('THE PICK')), {name: 'Shard storm (round 3)'}));''', 1)
sys.stdout.write(s)" > "$out"
rm -f "$out.head"
wc -c "$out"
