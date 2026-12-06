// stack VM fib 20 test

// VM opcodes...
var NOP = 0;
var PUSH_K = 1;
var PUSH_L = 2;
var ADD = 3;
var SUB = 4;
var EQ = 5;
var LT = 6;
var GT = 7;
var JUMP_FALSE = 8;
var JUMP_TRUE = 9;
var JUMP = 10;
var CALL = 11;
var RET = 12;

/**
 * VM constructor
 * @param {{code: any[], konsts: any[]}} program 
 */
var VM = function (program) {
    var programEntryChunkId = program.entryId;
    var mainChunk = program.chunks[programEntryChunkId];

    this.frames = {
        prev: null,
        calleeId: 1,
        callerBp: 0,
        callerRetPc: 2,
        calleeBp: 0
    };

    this.running = true;
    this.bp = 0;
    this.sp = -1;
    this.pc = 0;
    this.stack = Array(1024);
    this.stack.fill(null);
    this.code = mainChunk.code;
    this.kp = mainChunk.konsts;
    this.pg = program;
};

VM.prototype.nop = function () {
    this.pc += 1;
};

VM.prototype.pushK = function (kId) {
    this.sp += 1;
    this.stack[this.sp] = this.kp[kId];
    this.pc += 1;
};

VM.prototype.pushL = function (lId) {
    this.sp += 1;
    this.stack[this.sp] = this.stack[this.bp + lId];
    this.pc += 1;
};

VM.prototype.add = function () {
    this.sp -= 1;

    var lhs = this.stack[this.sp];
    var rhs = this.stack[this.sp + 1];

    this.stack[this.sp] = lhs + rhs;

    this.pc += 1;
};

VM.prototype.sub = function () {
    this.sp -= 1;

    var lhs = this.stack[this.sp];
    var rhs = this.stack[this.sp + 1];

    this.stack[this.sp] = lhs - rhs;

    this.pc += 1;
};

VM.prototype.eq = function () {
    this.sp -= 1;

    var lhs = this.stack[this.sp];
    var rhs = this.stack[this.sp + 1];

    this.stack[this.sp] = lhs === rhs;

    this.pc += 1;
};

VM.prototype.lt = function () {
    this.sp -= 1;

    var lhs = this.stack[this.sp];
    var rhs = this.stack[this.sp + 1];

    this.stack[this.sp] = lhs < rhs;

    this.pc += 1;
};

VM.prototype.gt = function () {
    this.sp -= 1;

    var lhs = this.stack[this.sp];
    var rhs = this.stack[this.sp + 1];

    this.stack[this.sp] = lhs > rhs;

    this.pc += 1;
};

VM.prototype.jumpElse = function (bcOffset) {
    var tested = this.stack[this.sp];

    this.sp -= 1;

    if (!tested) {
        this.pc = bcOffset;
    } else {
        this.pc += 1;
    }
};

VM.prototype.jumpIf = function (bcOffset) {
    var tested = this.stack[this.sp];

    this.sp -= 1;

    if (tested) {
        this.pc = bcOffset;
    } else {
        this.pc += 1;
    }
};

VM.prototype.jump = function (bcOffset) {
    this.pc = bcOffset;
};

VM.prototype.call = function (chunkId, argCount) {
    var calleeChunk = this.pg.chunks[chunkId];
    var tempCalleeBp = this.sp - argCount + 1;

    this.frames = {
        prev: this.frames,
        calleeId: chunkId,
        callerBp: this.bp,
        callerRetPc: this.pc + 1,
        calleeBp: tempCalleeBp
    };

    this.bp = tempCalleeBp;
    this.pc = 0;
    this.code = calleeChunk.code;
    this.kp = calleeChunk.konsts;
};

VM.prototype.ret = function () {
    var expiringFrame = this.frames;
    
    this.stack[this.bp] = this.stack[this.sp];
    this.sp = this.bp;
    this.bp = expiringFrame.callerBp;
    this.pc = expiringFrame.callerRetPc;

    if (expiringFrame.prev != null) {
        var callerChunk = this.pg.chunks[expiringFrame.prev.calleeId];

        this.code = callerChunk.code;
        this.kp = callerChunk.konsts;
    }

    this.frames = this.frames.prev;

    if (this.frames == null) {
        this.running = false;
    }
};

VM.prototype.run = function () {
    var inst;

    while (this.running) {
        inst = this.code[this.pc];

        if (inst.op == NOP) {
            this.nop();
        } else if (inst.op == PUSH_K) {
            this.pushK(inst.a1);
        } else if (inst.op == PUSH_L) {
            this.pushL(inst.a1);
        } else if (inst.op == ADD) {
            this.add();
        } else if (inst.op == SUB) {
            this.sub();
        } else if (inst.op == EQ) {
            this.eq();
        } else if (inst.op == LT) {
            this.lt();
        } else if (inst.op == GT) {
            this.gt();
        } else if (inst.op == JUMP_FALSE) {
            this.jumpElse(inst.a1);
        } else if (inst.op == JUMP_TRUE) {
            this.jumpIf(inst.a1);
        } else if (inst.op == JUMP) {
            this.jump(inst.a1);
        } else if (inst.op == CALL) {
            this.call(inst.a1, inst.a2);
        } else if (inst.op == RET) {
            this.ret();
        } else {}
    }

    return this.stack[0];
};

var fibProgram = {
    chunks: [
        { // proc fib(n):
            code: [
                // if n < 2: ret n;
                {op: PUSH_L, a1: 0, a2: 0}, // 2 2
                {op: PUSH_K, a1: 1, a2: 0}, // 2 2
                {op: LT, a1: 0, a2: 0}, // 2 2
                {op: JUMP_FALSE, a1: 6, a2: 0}, // 2 2
                {op: PUSH_L, a1: 0, a2: 0},
                {op: RET, a1: 0, a2: 0},
                // fib(n - 1)...
                {op: PUSH_L, a1: 0, a2: 0},
                {op: PUSH_K, a1: 0, a2: 0},
                {op: SUB, a1: 0, a2: 0},
                {op: CALL, a1: 0, a2: 1},
                // fib(n - 2)...
                {op: PUSH_L, a1: 0, a2: 0},
                {op: PUSH_K, a1: 1, a2: 0},
                {op: SUB, a1: 0, a2: 0},
                {op: CALL, a1: 0, a2: 1},
                // ret lhs + rhs;
                {op: ADD, a1: 0, a2: 0},
                {op: RET, a1: 0, a2: 0},
            ],
            konsts: [1, 2]
        },
        { // proc main():
            code: [
                {op: PUSH_K, a1: 0, a2: 0},
                {op: CALL, a1: 0, a2: 1},
                {op: RET, a1: 0, a2: 0},
            ],
            konsts: [10]
        }
    ],
    entryId: 1
};

var vm = new VM(fibProgram);

var ans = vm.run();

console.log(ans);
