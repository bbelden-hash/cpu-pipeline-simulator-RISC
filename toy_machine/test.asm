

# Cache Review: Sweep 9 Blocks Twice
# Cache block size: 16 bytes

LOAD_I R1, 0

# PASS 1: Nine distinct cache blocks

LOAD_B R2, 0(R1)
LOAD_B R2, 16(R1)
LOAD_B R2, 32(R1)
LOAD_B R2, 48(R1)
LOAD_B R2, 64(R1)
LOAD_B R2, 80(R1)
LOAD_B R2, 96(R1)
LOAD_B R2, 112(R1)
LOAD_B R2, 128(R1)

# PASS 2: Same nine cache blocks

LOAD_B R2, 0(R1)
LOAD_B R2, 16(R1)
LOAD_B R2, 32(R1)
LOAD_B R2, 48(R1)
LOAD_B R2, 64(R1)
LOAD_B R2, 80(R1)
LOAD_B R2, 96(R1)
LOAD_B R2, 112(R1)
LOAD_B R2, 128(R1)

HALT
