cp "$PBD/ex/ctl-03-tank-level/2-pi.psf" .
# ten times as fast as the clock, so that the swing can be caught
sed -i 's/"duration": 400,/"duration": 400, "speed": 10,/' 2-pi.psf
