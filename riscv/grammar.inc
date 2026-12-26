operation
	: PSEUDOOP_RV32				{ rv64 = 0; }
	| PSEUDOOP_RV64				{ rv64 = 1; }

	| RTYPE REG ',' REG ',' REG		{ emit4($1|RD($2)|RS1($4)|RS2($6)); }
	| RTYPE REG ',' REG ',' '(' REG ')'	{ emit4($1|RD($2)|RS2($4)|RS1($7)); }
	| RTYPE64 REG ',' REG ',' REG		{ check_rv64(); emit4($1|RD($2)|RS1($4)|RS2($6)); }
	| RTYPE64 REG ',' REG ',' '(' REG ')'	{ check_rv64(); emit4($1|RD($2)|RS2($4)|RS1($7)); }

	| LRTYPE REG ',' '(' REG ')'		{ emit4($1|RD($2)|RS1($5)); }
	| LRTYPE REG ',' REG			{ emit4($1|RD($2)|RS1($4)); }
	| LRTYPE64 REG ',' '(' REG ')'		{ check_rv64(); emit4($1|RD($2)|RS1($5)); }
	| LRTYPE64 REG ',' REG			{ check_rv64(); emit4($1|RD($2)|RS1($4)); }

	| ITYPE REG ',' imm12 '(' REG ')'	{ emit4($1|RD($2)|RS1($6)|IMM12I($4.val)); }
	| ITYPE REG ',' '(' REG ')'		{ emit4($1|RD($2)|RS1($5)|IMM12I(0)); }
	| ITYPE REG ',' REG ',' imm12		{ emit4($1|RD($2)|RS1($4)|IMM12I($6.val)); }

	| ITYPE64 REG ',' imm12 '(' REG ')'	{ check_rv64(); emit4($1|RD($2)|RS1($6)|IMM12I($4.val)); }
	| ITYPE64 REG ',' '(' REG ')'		{ check_rv64(); emit4($1|RD($2)|RS1($5)|IMM12I(0)); }
	| ITYPE64 REG ',' REG ',' imm12		{ check_rv64(); emit4($1|RD($2)|RS1($4)|IMM12I($6.val)); }

	| SHIFTI REG ',' REG ',' expr		{
							int bits = rv64 ? 6 : 5;
							if (!fitx($6.val, bits))
								serror("shift amount out of range");
							emit4($1|RD($2)|RS1($4)|((int)($6.val & ((1 << bits) - 1)) << 20));
						}
	| SHIFTIW REG ',' REG ',' expr		{
							check_rv64();
							if (!fitx($6.val, 5))
								serror("word shift amount out of range");
							emit4($1|RD($2)|RS1($4)|((int)($6.val & 0x1f) << 20));
						}

	| STYPE REG ',' imm12 '(' REG ')'	{ emit4($1|RS1($6)|RS2($2)|IMM12S($4.val)); }
	| STYPE REG ',' '(' REG ')'		{ emit4($1|RS1($5)|RS2($2)|IMM12S(0)); }
	| STYPE64 REG ',' imm12 '(' REG ')'	{ check_rv64(); emit4($1|RS1($6)|RS2($2)|IMM12S($4.val)); }
	| STYPE64 REG ',' '(' REG ')'		{ check_rv64(); emit4($1|RS1($5)|RS2($2)|IMM12S(0)); }

	| UTYPE REG ',' imm21			{ emit4($1|RD($2)|IMM20U($4.val)); }

	| LI REG ',' expr			{ emit_li($2, $4.val); }
	| LA REG ',' expr			{
							int32_t off = (int32_t)($4.val - DOTVAL);
							int32_t hi = (off + 0x800) & 0xFFFFF000;
							emit4(0x17|RD($2)|hi);
							emit4(0x13|RD($2)|RS1($2)|IMM12I(off&0xFFF));
						}

	| IMPLICIT				{ emit4($1); }
	| CSROP REG ',' CSR ',' REG		{ emit4($1|RD($2)|RS1($6)|IMM12I($4)); }
	| CSROPI REG ',' CSR ',' imm5		{ emit4($1|RD($2)|RS1($6.val)|IMM12I($4)); }
	| CSRW CSR ',' imm5			{ emit4($1|FUNC3(4)|RS1($4.val)|IMM12I($2)); }
	| CSRW CSR ',' REG			{ emit4($1|RS1($4)|IMM12I($2)); }
	| CSRR REG ',' CSR			{ emit4($1|RD($2)|IMM12I($4)); }
	| JALR REG ',' imm12 '(' REG ')'	{ emit4($1|RD($2)|RS1($6)|IMM12I($4.val)); }
	| JALR imm12 '(' REG ')'		{ emit4($1|RD(1)|RS1($4)|IMM12I($2.val)); }
	| JALR REG				{ emit4($1|RD(1)|RS1($2)|IMM12I(0)); }
	| JR imm12 '(' REG ')'			{ emit4($1|RD(0)|RS1($4)|IMM12I($2.val)); }
	| JR REG				{ emit4($1|RD(0)|RS1($2)|IMM12I(0)); }
	| JAL REG ',' offset21			{ emit4($1|RD($2)|IMM20J($4.val)); }
	| JAL offset21				{ emit4($1|RD(1)|IMM20J($2.val)); }
	| JUMP offset21				{ emit4($1|RD(0)|IMM20J($2.val)); }
	| BRANCH REG ',' REG ',' imm13		{ emit4($1|RS1($2)|RS2($4)|IMM13B($6.val)); }
	| BRANCHSW REG ',' REG ',' imm13	{ emit4($1|RS1($4)|RS2($2)|IMM13B($6.val)); }
	| BRANCHZ REG ',' imm13			{ emit4($1|RS1($2)|RS2(0)|IMM13B($4.val)); }
	| BRANCHZSW REG ',' imm13		{ emit4($1|RS1(0)|RS2($2)|IMM13B($4.val)); }

	| LOGICOP REG ',' REG			{ emit4($1|RD($2)|RS1($4)); }
	| LOGICOP64 REG ',' REG			{ check_rv64(); emit4($1|RD($2)|RS1($4)); }
	| NEG REG ',' REG			{ emit4($1|RD($2)|RS2($4)); }
	| NEG64 REG ',' REG			{ check_rv64(); emit4($1|RD($2)|RS2($4)); }
	;

imm5	: expr		{ $$ = $1; fit(fitx($$.val, 5)); }
	;

imm12	: expr		{ $$ = $1; fit(fitx($$.val + 2048, 12)); }
	;

imm13	: expr		{
#ifdef OBJECT_FORMAT
				if (obj_is_active() && relo_needed($1.typ, RELO4 | RELPC | RV_RELO_BRANCH)) {
					newrelo_addend($1.typ, RELO4 | RELPC | RV_RELO_BRANCH, (int64_t)$1.val);
					$$.typ = S_ABS;
					$$.val = 0;
				} else
#endif
				{
					$$.typ = S_ABS;
					$$.val = ($1.val - DOTVAL);
					if (pass != PASS_1) {
						if ($$.val & 1) serror("misaligned branch");
						fit(fitx($$.val + 4096, 13));
					}
				}
			}
	;

imm21	: expr		{ $$ = $1; fit(fitx($$.val, 20)); }
	;

offset21
	: expr		{
#ifdef OBJECT_FORMAT
				if (obj_is_active() && relo_needed($1.typ, RELO4 | RELPC | RV_RELO_JAL)) {
					newrelo_addend($1.typ, RELO4 | RELPC | RV_RELO_JAL, (int64_t)$1.val);
					$$.typ = S_ABS;
					$$.val = 0;
				} else
#endif
				{
					$$.typ = S_ABS;
					$$.val = ($1.val - DOTVAL);
					if (pass != PASS_1) {
						if ($$.val & 1) serror("misaligned jump");
						fit(fitx($$.val + 1048576, 21));
					}
				}
			}
	;
