/*
    test GC on many throwaway BSTs
    provided by random.org: 16 random integers 1 to 50
*/

var makeNode = (data, left, right) => {
    return {
        n: data,
        l: left,
        r: right
    };
};

var putNode = (root, node) => {
    var prev = null, curr = root, x = node.n, dir = 0;

    while (curr != null) {
        if (x < curr.n) {
            prev = curr;
            curr = curr.l;
            dir = -1;
        } else if (x > curr.n) {
            prev = curr;
            curr = curr.r;
            dir = 1;
        } else {
            dir = 0;
            break;
        }
    }

    if (dir == -1) {
        prev.l = node;
    } else if (dir == 1) {
        prev.r = node;
    }
};

var testTree = (items, n) => {
    var root = makeNode(items[0], null, null);
    var itemPos = 1;

    for (; itemPos < n; itemPos += 1) {
        var temp = items[itemPos];

        putNode(root, makeNode(temp, null, null));
    }
};

var sample = [28, 40, 6, 4, 33, 16, 12, 38, 17, 33, 8, 12, 37, 9, 25, 47], trashIters = 690;

for (; trashIters > 0; trashIters -= 1) {
    var foo = testTree(sample, 16);
}
