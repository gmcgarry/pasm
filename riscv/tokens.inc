%token PSEUDOOP_RV32 PSEUDOOP_RV64
%token <y_word> CSRR CSRW CSROP CSROPI
%token <y_word> IMPLICIT
%token <y_word> JALR JR
%token <y_word> JAL JUMP
%token <y_word> BRANCH BRANCHZ BRANCHSW BRANCHZSW
%token <y_word> LOGICOP LOGICOP64 NEG NEG64

%token <y_word> ITYPE ITYPE64 RTYPE RTYPE64 STYPE STYPE64 UTYPE
%token <y_word> SHIFTI SHIFTIW
%token <y_word> LRTYPE LRTYPE64
%token <y_word> REG CSR

%token <y_word> SIZE

%token <y_word> LI LA

%type <y_expr> imm5 imm12 imm13 imm21 offset21
