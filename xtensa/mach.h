int b4const(ADDR_T imm4);
int b4constu(ADDR_T imm4);

void literal(item_t *ident, expr_t e);
void literal2(item_t *ident, expr_t e1, expr_t e2);

extern int use_litbase;
