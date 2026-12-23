# RV32I command processor. Submit, wait until idle, repeat.
sw x0, 0(x0)
lw x1, 4(x0)
beq x1, x0, -4
jal x0, -12
