#include "c.h"

#define I(f) m1_##f

static int argsize;
static int frame_words;
static int depth;

static void eval(Node p);
static void lpush(Node p);

static void unsupported(const char *what) {
	static int reported;

	if (!reported++)
		error("micro1: %s is not supported\n", what);
}

static void checktype(Node p) {
	if (optype(p->op) == F)
		unsupported("floating point");
}

static int isframe(Node p) {
	return generic(p->op) == ADDRL || generic(p->op) == ADDRF;
}

static int slot(Node p) {
	assert(isframe(p));
	if (generic(p->op) == ADDRF)
		return frame_words + p->syms[0]->x.offset + depth;
	return argsize + p->syms[0]->x.offset + depth;
}

static int isintconst(Node p) {
	return generic(p->op) == CNST && optype(p->op) != F;
}

static unsigned cvalue(Node p) {
	Value v = p->syms[0]->u.c.v;

	switch (optype(p->op)) {
	case I: return v.i & 0xFFFF;
	case P: return (unsigned long)v.p & 0xFFFF;
	default: return v.u & 0xFFFF;
	}
}

static int signedvalue(unsigned v) {
	return v >= 0x8000 ? (int)v - 0x10000 : (int)v;
}

static int issmall(Node p) {
	return isintconst(p) && signedvalue(cvalue(p)) >= -128
		&& signedvalue(cvalue(p)) <= 127;
}

static int isbyte(Node p) {
	return isintconst(p) && cvalue(p) <= 255;
}

static int islong(Node p) {
	return (optype(p->op) == I || optype(p->op) == U) && opsize(p->op) == 2;
}

static int issimple(Node p) {
	if (islong(p))
		return 0;
	switch (generic(p->op)) {
	case CNST: case ADDRG: case ADDRF: case ADDRL:
		return 1;
	case INDIR:
		return optype(p->op) != B && (isframe(p->kids[0])
			|| generic(p->kids[0]->op) == ADDRG);
	case CVI: case CVU: case CVP:
		return !islong(p->kids[0]) && issimple(p->kids[0]);
	}
	return 0;
}

static void frameaddr(int r, int off) {
	if (off >= -128 && off <= 127)
		print("\tLEA %d,%d(3)\n", r, off);
	else {
		print("\tLDI %d,%d\n", r, off);
		print("\tADD %d,(3)\n", r);
	}
}

static void loadslot(int r, int off) {
	if (off <= 127)
		print("\tLX %d,%d(3)\n", r, off);
	else {
		frameaddr(r, off);
		print("\tLX %d,0(%d)\n", r, r);
	}
}

static void storeslot(int r, int off) {
	if (off <= 127)
		print("\tSTX %d,%d(3)\n", r, off);
	else {
		assert(r != 2);
		frameaddr(2, off);
		print("\tSTX %d,0(2)\n", r);
	}
}

static void load(Node p, int r) {
	checktype(p);
	switch (generic(p->op)) {
	case CNST:
		print("\tLDI %d,%d\n", r, cvalue(p));
		break;
	case ADDRG:
		print("\tLDI %d,%s\n", r, p->syms[0]->x.name);
		break;
	case ADDRF: case ADDRL:
		frameaddr(r, slot(p));
		break;
	case INDIR:
		if (isframe(p->kids[0]))
			loadslot(r, slot(p->kids[0]));
		else {
			load(p->kids[0], r);
			print("\tLX %d,0(%d)\n", r, r);
		}
		break;
	case CVI: case CVU: case CVP:
		load(p->kids[0], r);
		break;
	default:
		assert(0);
	}
}

static void push(void) {
	print("\tLEA 3,-1(3)\n");
	print("\tSTX 0,0(3)\n");
	depth++;
}

static void pop(int r) {
	print("\tLX %d,0(3)\n", r);
	print("\tLEA 3,1(3)\n");
	depth--;
}

static void two(Node l, Node r) {
	if (issimple(r)) {
		eval(l);
		load(r, 1);
	} else if (issimple(l)) {
		eval(r);
		print("\tLEA 1,0(0)\n");
		load(l, 0);
	} else {
		eval(r);
		push();
		eval(l);
		pop(1);
	}
}

static int address(Node p) {
	if (generic(p->op) == ADD && issmall(p->kids[1])) {
		eval(p->kids[0]);
		return signedvalue(cvalue(p->kids[1]));
	}
	eval(p);
	return 0;
}

static void shift(Node p) {
	int left = generic(p->op) == LSH;
	int arith = !left && optype(p->op) == I;
	const char *op = arith ? "SA" : "SL";

	if (isintconst(p->kids[1])) {
		unsigned n = cvalue(p->kids[1]);
		eval(p->kids[0]);
		if (n >= 16 && !arith)
			print("\tLC 0,0\n");
		else if (n > 0)
			print("\t%s 0,%d\n", op, left ? (int)n : -(int)(n > 15 ? 15 : n));
	} else {
		int loop = genlabel(1), done = genlabel(1);
		two(p->kids[0], p->kids[1]);
		print("\tCMP 1,0\n");
		print("\tBZ $S%d\n", done);
		print("$S%d:\n", loop);
		print("\t%s 0,%d\n", op, left ? 1 : -1);
		print("\tSUB 1,1\n");
		print("\tBNZ $S%d\n", loop);
		print("$S%d:\n", done);
	}
}

static void multiply(Node p) {
	if (isbyte(p->kids[1])) {
		eval(p->kids[0]);
		print("\tMULT 0,%d\n", cvalue(p->kids[1]));
	} else {
		two(p->kids[0], p->kids[1]);
		print("\tLEA 2,0(1)\n");
		print("\tMULT 0,(2)\n");
	}
	print("\tLEA 0,0(1)\n");
}

static void divide(Node p) {
	int mod = generic(p->op) == MOD;
	Node r = p->kids[1];
	int safe = isintconst(r) && cvalue(r) >= 1 && cvalue(r) <= 0x8000;
	int small = genlabel(1), less = genlabel(1), done = genlabel(1);

	two(p->kids[0], r);
	if (!safe) {
		print("\tCMP 1,0\n");
		print("\tBNM $S%d\n", small);
		print("\tLEA 2,0(1)\n");
		print("\tCMP 0,(2)\n");
		print("\tBC $S%d\n", less);
		print(mod ? "\tSUB 0,(2)\n" : "\tLC 0,1\n");
		print("\tJMP $S%d\n", done);
		print("$S%d:\n", less);
		if (!mod)
			print("\tLC 0,0\n");
		print("\tJMP $S%d\n", done);
		print("$S%d:\n", small);
	}
	print("\tLEA 2,0(1)\n");
	print("\tLEA 1,0(0)\n");
	print("\tLC 0,0\n");
	print("\tDIV 0,(2)\n");
	if (!mod)
		print("\tLEA 0,0(1)\n");
	if (!safe)
		print("$S%d:\n", done);
}

static void signeddivide(Node p) {
	two(p->kids[0], p->kids[1]);
	storeslot(0, depth);
	storeslot(1, 1 + depth);
	print("\tCALL %s\n", generic(p->op) == MOD ? "__mod" : "__div");
}

static void pushpair(int hi) {
	print("\tLEA 3,-2(3)\n");
	print("\tSTX 0,0(3)\n");
	print("\tSTX %d,1(3)\n", hi);
	depth += 2;
}

static void drop(int n) {
	print("\tLEA 3,%d(3)\n", n);
	depth -= n;
}

static void gencall(Node p);

static void lcall(Node p) {
	static const char *name[2][3] = {
		{ "__lmul", "__ldiv", "__lmod" },
		{ "__lmul", "__ludiv", "__lumod" },
	};
	int i, g = generic(p->op);

	lpush(p->kids[0]);
	lpush(p->kids[1]);
	for (i = 0; i < 4; i++) {
		print("\tLX 0,%d(3)\n", i < 2 ? i + 2 : i - 2);
		storeslot(0, i + depth);
	}
	drop(4);
	assert(depth == 0);
	print("\tCALL %s\n", name[optype(p->op) == U][g == MUL ? 0 : g == DIV ? 1 : 2]);
	pushpair(2);
}

static void lshift(Node p) {
	int left = generic(p->op) == LSH;
	int arith = !left && optype(p->op) == I;
	int loop = genlabel(1), keep = genlabel(1), done = genlabel(1);

	lpush(p->kids[0]);
	eval(p->kids[1]);
	push();
	print("\tCMP 0,0\n");
	print("\tBZ $S%d\n", done);
	print("\tLX 0,1(3)\n");
	print("\tLX 1,2(3)\n");
	print("$S%d:\n", loop);
	if (left) {
		print("\tSL 1,1\n");
		print("\tCMP 0,0\n");
		print("\tBNM $S%d\n", keep);
		print("\tLEA 1,1(1)\n");
		print("$S%d:\n", keep);
		print("\tSL 0,1\n");
	} else {
		print("\tSL 0,-1\n");
		print("\tLEA 2,0(1)\n");
		print("\tAND 2,1\n");
		print("\tBZ $S%d\n", keep);
		print("\tLDI 2,32768\n");
		print("\tOR 0,(2)\n");
		print("$S%d:\n", keep);
		print("\t%s 1,-1\n", arith ? "SA" : "SL");
	}
	print("\tLX 2,0(3)\n");
	print("\tSUB 2,1\n");
	print("\tSTX 2,0(3)\n");
	print("\tBNZ $S%d\n", loop);
	print("\tSTX 0,1(3)\n");
	print("\tSTX 1,2(3)\n");
	print("$S%d:\n", done);
	drop(1);
}

static void lpush(Node p) {
	int i;

	checktype(p);
	assert(islong(p));
	switch (generic(p->op)) {
	case CNST: {
		unsigned long v = optype(p->op) == I
			? (unsigned long)p->syms[0]->u.c.v.i : p->syms[0]->u.c.v.u;
		print("\tLDI 0,%d\n", (int)(v & 0xFFFF));
		print("\tLDI 1,%d\n", (int)((v >> 16) & 0xFFFF));
		pushpair(1);
		return;
	}
	case INDIR:
		if (isframe(p->kids[0])) {
			loadslot(0, slot(p->kids[0]));
			loadslot(1, slot(p->kids[0]) + 1);
		} else {
			eval(p->kids[0]);
			print("\tLX 1,1(0)\n");
			print("\tLX 0,0(0)\n");
		}
		pushpair(1);
		return;
	case CVI: case CVU: case CVP:
		if (islong(p->kids[0])) {
			lpush(p->kids[0]);
			return;
		}
		eval(p->kids[0]);
		if (generic(p->op) == CVI || optype(p->kids[0]->op) == I) {
			if (optype(p->kids[0]->op) == I) {
				print("\tLEA 1,0(0)\n");
				print("\tSA 1,-15\n");
			} else
				print("\tLC 1,0\n");
		} else
			print("\tLC 1,0\n");
		pushpair(1);
		return;
	case CALL:
		gencall(p);
		pushpair(2);
		return;
	case MUL: case DIV: case MOD:
		lcall(p);
		return;
	case LSH: case RSH:
		lshift(p);
		return;
	case NEG: case BCOM: {
		lpush(p->kids[0]);
		print("\tLDI 1,65535\n");
		print("\tLX 0,0(3)\n");
		print("\tXOR 0,(1)\n");
		print("\tLX 2,1(3)\n");
		print("\tXOR 2,(1)\n");
		if (generic(p->op) == NEG) {
			int skip = genlabel(1);
			print("\tLEA 0,1(0)\n");
			print("\tCMP 0,0\n");
			print("\tBNZ $S%d\n", skip);
			print("\tLEA 2,1(2)\n");
			print("$S%d:\n", skip);
		}
		print("\tSTX 0,0(3)\n");
		print("\tSTX 2,1(3)\n");
		return;
	}
	}
	lpush(p->kids[0]);
	lpush(p->kids[1]);
	switch (generic(p->op)) {
	case ADD: case SUB: {
		int add = generic(p->op) == ADD, skip = genlabel(1);
		print("\tLX 0,2(3)\n");
		print("\tLX 1,0(3)\n");
		print("\tLX 2,3(3)\n");
		if (add)
			print("\tADD 0,(1)\n");
		print("\tCMP 0,(1)\n");
		print("\tBNC $S%d\n", skip);
		print("\tLEA 2,%d(2)\n", add ? 1 : -1);
		print("$S%d:\n", skip);
		if (!add)
			print("\tSUB 0,(1)\n");
		print("\tSTX 0,2(3)\n");
		print("\tLX 1,1(3)\n");
		print("\t%s 2,(1)\n", add ? "ADD" : "SUB");
		print("\tSTX 2,3(3)\n");
		break;
	}
	case BAND: case BOR: case BXOR:
		for (i = 0; i < 2; i++) {
			print("\tLX 0,%d(3)\n", i + 2);
			print("\tLX 1,%d(3)\n", i);
			print("\t%s 0,(1)\n", generic(p->op) == BAND ? "AND"
				: generic(p->op) == BOR ? "OR" : "XOR");
			print("\tSTX 0,%d(3)\n", i + 2);
		}
		break;
	default:
		assert(0);
	}
	drop(2);
}

static void gencall(Node p) {
	assert(depth == 0);
	if (generic(p->kids[0]->op) == ADDRG)
		print("\tCALL %s\n", p->kids[0]->syms[0]->x.name);
	else {
		eval(p->kids[0]);
		print("\tLEA 2,0(0)\n");
		print("\tCALLR\n");
	}
}

static void eval(Node p) {
	const char *op = NULL;

	checktype(p);
	assert(!islong(p));
	if (issimple(p)) {
		load(p, 0);
		return;
	}
	switch (generic(p->op)) {
	case INDIR: {
		int d = address(p->kids[0]);
		print("\tLX 0,%d(0)\n", d);
		return;
	}
	case CVI: case CVU: case CVP:
		checktype(p->kids[0]);
		if (islong(p->kids[0])) {
			lpush(p->kids[0]);
			print("\tLX 0,0(3)\n");
			drop(2);
		} else
			eval(p->kids[0]);
		return;
	case CALL:
		gencall(p);
		return;
	case NEG:
		eval(p->kids[0]);
		print("\tLEA 1,0(0)\n");
		print("\tLC 0,0\n");
		print("\tSUB 0,(1)\n");
		return;
	case BCOM:
		eval(p->kids[0]);
		print("\tLDI 1,65535\n");
		print("\tXOR 0,(1)\n");
		return;
	case LSH: case RSH:
		shift(p);
		return;
	case MUL:
		multiply(p);
		return;
	case DIV: case MOD:
		if (optype(p->op) == I)
			signeddivide(p);
		else
			divide(p);
		return;
	case ADD: case SUB:
		if (isintconst(p->kids[1])) {
			int v = signedvalue(cvalue(p->kids[1]));
			if (generic(p->op) == SUB)
				v = -v;
			if (v >= -128 && v <= 127) {
				eval(p->kids[0]);
				print("\tLEA 0,%d(0)\n", v);
				return;
			}
		}
		op = generic(p->op) == ADD ? "ADD" : "SUB";
		break;
	case BAND: op = "AND"; break;
	case BOR:  op = "OR";  break;
	case BXOR: op = "XOR"; break;
	default:
		assert(0);
	}
	if (isbyte(p->kids[1])) {
		eval(p->kids[0]);
		print("\t%s 0,%d\n", op, cvalue(p->kids[1]));
	} else {
		two(p->kids[0], p->kids[1]);
		print("\t%s 0,(1)\n", op);
	}
}

static void compare(Node p) {
	int g = generic(p->op);
	int sign = optype(p->op) == I && g != EQ && g != NE;
	const char *lab = p->syms[0]->x.name;
	Node l = p->kids[0], r = p->kids[1];

	checktype(l);
	if (islong(l)) {
		int low = genlabel(1);
		lpush(l);
		lpush(r);
		print("\tLX 0,3(3)\n");
		print("\tLX 1,1(3)\n");
		if (sign) {
			print("\tLDI 2,32768\n");
			print("\tXOR 0,(2)\n");
			print("\tXOR 1,(2)\n");
		}
		print("\tCMP 0,(1)\n");
		print("\tBNZ $S%d\n", low);
		print("\tLX 0,2(3)\n");
		print("\tLX 1,0(3)\n");
		print("$S%d:\n", low);
		drop(4);
		if (g == GT || g == LE) {
			print("\tLEA 2,0(0)\n");
			print("\tCMP 1,(2)\n");
		} else
			print("\tCMP 0,(1)\n");
	} else if (isintconst(r) && cvalue(r) == 0) {
		eval(l);
		print("\tCMP 0,0\n");
		switch (g) {
		case EQ: print("\tBZ %s\n", lab); break;
		case NE: print("\tBNZ %s\n", lab); break;
		case LT: if (sign) print("\tBM %s\n", lab); break;
		case GE: print(sign ? "\tBNM %s\n" : "\tJMP %s\n", lab); break;
		case LE:
			print("\tBZ %s\n", lab);
			if (sign)
				print("\tBM %s\n", lab);
			break;
		case GT:
			if (sign) {
				int skip = genlabel(1);
				print("\tBZ $S%d\n", skip);
				print("\tBNM %s\n", lab);
				print("$S%d:\n", skip);
			} else
				print("\tBNZ %s\n", lab);
			break;
		default: assert(0);
		}
		return;
	} else if ((g == EQ || g == NE) && isbyte(r)) {
		eval(l);
		print("\tCMP 0,%d\n", cvalue(r));
	} else {
		if (sign && isintconst(r)) {
			eval(l);
			print("\tLDI 2,32768\n");
			print("\tXOR 0,(2)\n");
			print("\tLDI 1,%d\n", cvalue(r) ^ 0x8000);
		} else {
			two(l, r);
			if (sign) {
				print("\tLDI 2,32768\n");
				print("\tXOR 0,(2)\n");
				print("\tXOR 1,(2)\n");
			}
		}
		if (g == GT || g == LE) {
			print("\tLEA 2,0(0)\n");
			print("\tCMP 1,(2)\n");
		} else
			print("\tCMP 0,(1)\n");
	}
	switch (g) {
	case EQ: print("\tBZ %s\n", lab); break;
	case NE: print("\tBNZ %s\n", lab); break;
	case LT: case GT: print("\tBC %s\n", lab); break;
	case GE: case LE: print("\tBNC %s\n", lab); break;
	default: assert(0);
	}
}

static void genassign(Node p) {
	Node l = p->kids[0], r = p->kids[1];
	int d = 0;

	checktype(r);
	if (islong(p)) {
		lpush(r);
		if (isframe(l)) {
			for (d = 0; d < 2; d++) {
				print("\tLX 0,%d(3)\n", d);
				storeslot(0, slot(l) + d);
			}
		} else {
			eval(l);
			for (d = 0; d < 2; d++) {
				print("\tLX 1,%d(3)\n", d);
				print("\tSTX 1,%d(0)\n", d);
			}
		}
		drop(2);
		return;
	}
	if (isframe(l)) {
		eval(r);
		storeslot(0, slot(l));
		return;
	}
	if (generic(l->op) == ADDRG) {
		eval(r);
		load(l, 1);
		print("\tSTX 0,0(1)\n");
		return;
	}
	if (issimple(r)) {
		d = address(l);
		load(r, 1);
	} else {
		eval(r);
		push();
		d = address(l);
		pop(1);
	}
	print("\tSTX 1,%d(0)\n", d);
}

static void blockcopy(Node p) {
	int i, k, n = p->syms[0]->u.c.v.u;

	assert(generic(p->kids[1]->op) == INDIR);
	two(p->kids[0], p->kids[1]->kids[0]);
	for (i = k = 0; i < n; i++, k++) {
		if (k == 128) {
			print("\tLEA 0,127(0)\n");
			print("\tLEA 0,1(0)\n");
			print("\tLEA 1,127(1)\n");
			print("\tLEA 1,1(1)\n");
			k = 0;
		}
		print("\tLX 2,%d(1)\n", k);
		print("\tSTX 2,%d(0)\n", k);
	}
}

static void genstmt(Node p) {
	assert(depth == 0);
	switch (generic(p->op)) {
	case LABEL:
		print("%s:\n", p->syms[0]->x.name);
		break;
	case JUMP:
		if (generic(p->kids[0]->op) == ADDRG)
			print("\tJMP %s\n", p->kids[0]->syms[0]->x.name);
		else {
			eval(p->kids[0]);
			print("\tBIX 0,0\n");
		}
		break;
	case EQ: case NE: case LT: case LE: case GT: case GE:
		compare(p);
		break;
	case ASGN:
		if (optype(p->op) == B)
			blockcopy(p);
		else {
			checktype(p);
			genassign(p);
		}
		break;
	case ARG:
		checktype(p);
		if (islong(p)) {
			int i;
			lpush(p->kids[0]);
			for (i = 0; i < 2; i++) {
				print("\tLX 0,%d(3)\n", i);
				storeslot(0, p->x.argno + i + depth);
			}
			drop(2);
		} else {
			eval(p->kids[0]);
			storeslot(0, p->x.argno);
		}
		break;
	case CALL:
		checktype(p);
		gencall(p);
		break;
	case RET:
		if (p->kids[0]) {
			checktype(p);
			if (islong(p)) {
				lpush(p->kids[0]);
				print("\tLX 0,0(3)\n");
				print("\tLX 2,1(3)\n");
				drop(2);
			} else
				eval(p->kids[0]);
		}
		break;
	default:
		if (islong(p)) {
			lpush(p);
			drop(2);
		} else
			eval(p);
		break;
	}
	assert(depth == 0);
}

static void I(segment)(int n) {
	print(n == CODE ? "\t.code\n" : "\t.data\n");
}

static void I(address)(Symbol q, Symbol p, long n) {
	if (p->scope == GLOBAL || p->sclass == STATIC || p->sclass == EXTERN)
		q->x.name = stringf("%s%s%D", p->x.name, n >= 0 ? "+" : "", n);
	else {
		q->x.offset = p->x.offset + n;
		q->x.name = stringf("%d", q->x.offset);
	}
}

static void I(defaddress)(Symbol p) {
	print("\tDC %s\n", p->x.name);
}

static void I(defconst)(int suffix, int size, Value v) {
	unsigned long n = 0;
	int i;

	switch (suffix) {
	case I: n = v.i; break;
	case U: n = v.u; break;
	case P: n = (unsigned long)v.p; break;
	default: unsupported("floating point"); break;
	}
	for (i = 0; i < size; i++, n >>= 16)
		print("\tDC %d\n", (int)(n & 0xFFFF));
}

static void I(defstring)(int len, char *str) {
	int i;

	for (i = 0; i < len; i++)
		print("\tDC %d\n", (signed char)str[i] & 0xFFFF);
}

static void I(defsymbol)(Symbol p) {
	if (p->scope >= LOCAL && p->sclass == STATIC)
		p->x.name = stringf("$%d", genlabel(1));
	else if (p->scope == LABELS || p->generated)
		p->x.name = stringf("$%s", p->name);
	else
		p->x.name = p->name;
}

static void I(emit)(Node p) {
	print("\t.code\n");
	for (; p; p = p->link)
		genstmt(p);
}

static void I(export)(Symbol p) {
	print("\t.global %s\n", p->x.name);
}

static void frame(int enter) {
	int link = frame_words - 1;

	if (enter) {
		if (frame_words <= 128)
			print("\tLEA 3,%d(3)\n", -frame_words);
		else {
			print("\tLDI 2,%d\n", frame_words);
			print("\tSUB 3,(2)\n");
		}
		storeslot(1, link);
	} else {
		loadslot(1, link);
		{
			int n;
			for (n = frame_words; n > 127; n -= 127)
				print("\tLEA 3,127(3)\n");
			print("\tLEA 3,%d(3)\n", n);
		}
		print("\tBIX 1,0\n");
	}
}

static void I(function)(Symbol f, Symbol caller[], Symbol callee[], int ncalls) {
	int i;

	(*IR->segment)(CODE);
	offset = 0;
	for (i = 0; caller[i] && callee[i]; i++) {
		caller[i]->x.name = callee[i]->x.name = stringf("%d", offset);
		caller[i]->x.offset = callee[i]->x.offset = offset;
		offset += caller[i]->type->size;
	}
	maxargoffset = maxoffset = argoffset = offset = 0;
	gencode(caller, callee);
	argsize = maxargoffset;
	frame_words = argsize + maxoffset + 1;
	depth = 0;
	print("\t.code\n");
	print("%s:\n", f->x.name);
	frame(1);
	emitcode();
	print("\t.code\n");
	frame(0);
}

static void visit(Node p) {
	if (!p)
		return;
	visit(p->kids[0]);
	visit(p->kids[1]);
	switch (generic(p->op)) {
	case ARG:
		if (optype(p->op) == B)
			unsupported("passing this argument");
		p->x.argno = argoffset;
		argoffset += p->syms[0]->u.c.v.i;
		break;
	case CALL:
		if (argoffset > maxargoffset)
			maxargoffset = argoffset;
		argoffset = 0;
		break;
	case MUL: case DIV: case MOD:
		if (islong(p) && maxargoffset < 4)
			maxargoffset = 4;
		else if (generic(p->op) != MUL && optype(p->op) == I && maxargoffset < 2)
			maxargoffset = 2;
		break;
	}
}

static Node I(gen)(Node p) {
	Node q;

	for (q = p; q; q = q->link)
		visit(q);
	return p;
}

static void I(global)(Symbol p) {
	print("%s:\n", p->x.name);
}

static void I(import)(Symbol p) {}

static void I(local)(Symbol p) {
	p->x.name = stringf("%d", offset);
	p->x.offset = offset;
	offset += p->type->size;
}

static void I(progbeg)(int argc, char *argv[]) {}

static void I(progend)(void) {}

static void I(space)(int n) {
	print("\tDS %d\n", n);
}

Interface micro1IR = {
	1, 1, 0,	/* char */
	1, 1, 0,	/* short */
	1, 1, 0,	/* int */
	2, 1, 0,	/* long */
	2, 1, 0,	/* long long */
	2, 1, 1,	/* float */
	2, 1, 1,	/* double */
	2, 1, 1,	/* long double */
	1, 1, 0,	/* T* */
	0, 1, 0,	/* struct */
	1,		/* little_endian */
	1,		/* mulops_calls */
	0,		/* wants_callb */
	0,		/* wants_argb */
	1,		/* left_to_right */
	0,		/* wants_dag */
	0,		/* unsigned_char */
	I(address),
	blockbeg,
	blockend,
	I(defaddress),
	I(defconst),
	I(defstring),
	I(defsymbol),
	I(emit),
	I(export),
	I(function),
	I(gen),
	I(global),
	I(import),
	I(local),
	I(progbeg),
	I(progend),
	I(segment),
	I(space),
};
