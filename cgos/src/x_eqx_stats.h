/* the setup forms of x_solve_stats.h's types (inside x_eqx.c's sforms[]) */
#define VQ "None|P(A)|P(B)|P(C)|P(A or B)|P(A or B or C)|P(A given B)|P(B given A)|P(A given not B)|P(B given not A)" \
    "|P(A given C)|P(C given A)|P(A given not C)|P(C given not A)|P(B given C)|P(C given B)|P(B given not C)|P(C given not B)" \
    "|P(not A)|P(not B)|P(not C)|P(not (A or B))|P(not (A or B or C))|P(not A given B)|P(not B given A)|P(not A given not B)|P(not B given not A)" \
    "|P(not A given C)|P(not C given A)|P(not A given not C)|P(not C given not A)|P(not B given C)|P(not C given B)|P(not B given not C)|P(not C given not B)"
#define NOREG "(no region)"
    [XS_VENN] = { "Venn Diagram", "Venn Diagram", 15, (field_t const[]){
        { "Only A=", F_EXPR, D_NONE, 1, "Each region as printed: a\nnumber, or its letter (p). Two\ncircles: leave C empty", NOREG },
        { "Only B=", F_EXPR, D_NONE, 1, "Two numbers in a region:\ntype their sum, 0.08+0.25", NOREG },
        { "Only C=", F_EXPR, D_NONE, 1, NULL, NOREG },
        { "A and B only=", F_EXPR, D_NONE, 1, "Where A and B overlap,\noutside C", NOREG },
        { "A and C only=", F_EXPR, D_NONE, 1, NULL, NOREG },
        { "B and C only=", F_EXPR, D_NONE, 1, NULL, NOREG },
        { "A, B and C=", F_EXPR, D_NONE, 1, "Inside all three", NOREG },
        { "Outside=", F_EXPR, D_NONE, 1, "Outside every circle", "(empty: 0)" },
        { "Total=", F_NUM, D_NONE, 1, "Total: how many, if the\nregions are numbers of people\n(empty: probabilities, 1)", "(empty: 1)" },
        { "Independent:", F_CHOICE, D_NONE, 0, "Independent: if the question\nsays two of them are", "Not given|A and B|A and C|B and C" },
        { "Given:", F_CHOICE, D_NONE, 0, "Given: a probability the\nquestion gives. not B: B'", VQ },
        { "Its value=", F_NUM, D_NONE, 1, NULL, "(empty: none)" },
        { "Also given:", F_CHOICE, D_NONE, 0, NULL, VQ },
        { "Value=", F_NUM, D_NONE, 1, NULL, "(empty: none)" },
        { "Find:", F_CHOICE, D_NONE, 0, "Find: with a letter left, its\ngreatest and least values", VQ } } },
#define TROW(n, o, d) { "Row " n ", A=", F_NUM, D_NONE, o, d, o ? "(no row)" : NULL }, { "Row " n ", B=", F_NUM, D_NONE, o, NULL, o ? "(no row)" : NULL }, \
    { "Row " n " %=", F_NUM, D_NONE, 1, "%: how many in 100 of that row\nalso have H, e.g. work from\nhome (empty: no H)", "(empty: none)" }
    [XS_TABLE] = { "Two-Way Table, Venn", "Two-Way Table, Venn", 13, (field_t const[]){
        TROW("1", 0, "The table's numbers: A and B\nare its two columns"), TROW("2", 0, NULL), TROW("3", 1, NULL), TROW("4", 1, NULL),
        { "Circle:", F_CHOICE, D_NONE, 0, "Circle: the row that is an\nevent (the others: column A\nand H, the %)", "Row 1|Row 2|Row 3|Row 4" } } },
    [XS_BOTH] = { "Two Normals Both, Assumption", "Two Normals, Both", 9, (field_t const[]){
        { "X: mean=", F_NUM, D_NONE, 0, "X, Y: the two things measured,\neach Normal", NULL },
        { "X: SD=", F_NUM, D_NONE, 0, NULL, NULL },
        { "X: from=", F_NUM, D_NONE, 1, "From, To: what the question\nasks (more than: From only)", "(empty: no end)" },
        { "X: to=", F_NUM, D_NONE, 1, NULL, "(empty: no end)" },
        { "Y: mean=", F_NUM, D_NONE, 0, "The same units all through:\n5 minutes is 300 s", NULL },
        { "Y: SD=", F_NUM, D_NONE, 0, NULL, NULL },
        { "Y: from=", F_NUM, D_NONE, 1, NULL, "(empty: no end)" },
        { "Y: to=", F_NUM, D_NONE, 1, NULL, "(empty: no end)" },
        ACCROW } },
    [XS_PROFIT] = { "Expected Profit", "Expected Profit", 15, (field_t const[]){
        { "Mean " MU "=", F_NUM, D_NONE, 1, "What is measured is Normal;\nor fill in P(below), P(above)", "(or the P rows)" },
        { "SD " "\xe6\x51" "=", F_NUM, D_NONE, 1, NULL, "(or the P rows)" },
        { "Below x=", F_NUM, D_NONE, 1, "Below, Above: where the price\nchanges (one may be empty)", "(empty: none)" },
        { "Above x=", F_NUM, D_NONE, 1, NULL, "(empty: none)" },
        { "P(below)=", F_NUM, D_NONE, 1, "P(below), P(above): only when\nthere is no mean and SD", "(empty: found)" },
        { "P(above)=", F_NUM, D_NONE, 1, NULL, "(empty: found)" },
        { "Below, sold for=", F_NUM, D_NONE, 1, "All money in one unit:\n5p and 0.50 pounds: 5 and 50", "" },
        { "Between, sold for=", F_NUM, D_NONE, 1, "Between: or all the rest", "" },
        { "Above, sold for=", F_NUM, D_NONE, 1, NULL, "" },
        { "Below, extra cost=", F_NUM, D_NONE, 1, "Extra cost: only for those,\ne.g. to shorten them", "(empty: 0)" },
        { "Between, extra=", F_NUM, D_NONE, 1, NULL, "(empty: 0)" },
        { "Above, extra cost=", F_NUM, D_NONE, 1, NULL, "(empty: 0)" },
        { "Cost of each=", F_NUM, D_NONE, 1, "Cost of each: to make one", "(empty: 0)" },
        { "How many=", F_NUM, D_NONE, 1, "How many: 'per 500'", "(empty: 1)" },
        ACCROW } },
    [XS_JOINT] = { "Same P(S and X=x) for Every x", "Same P(S and X=x)", 9, (field_t const[]){
        { "1st x=", F_NUM, D_NONE, 0, "P(S and X=x) is the same for\nevery x. The x values of the\ntable, in order", NULL },
        { "2nd x=", F_NUM, D_NONE, 0, NULL, NULL },
        { "3rd x=", F_NUM, D_NONE, 1, NULL, "(empty: none)" },
        { "4th x=", F_NUM, D_NONE, 1, NULL, "(empty: none)" },
        { "5th x=", F_NUM, D_NONE, 1, NULL, "(empty: none)" },
        { "6th x=", F_NUM, D_NONE, 1, NULL, "(empty: none)" },
        { "P(S given X=x)=", F_EXPR, D_NONE, 0, "P(S given X=x): the model,\nwith its letter, e.g. k/x", NULL },
        { "Tried at x=", F_NUM, D_NONE, 1, "Tried at x: an experiment's x\nand the probability it found", "(empty: none)" },
        { "gave P=", F_NUM, D_NONE, 1, NULL, "(empty: none)" } } },
#define BAR(n, o) { "Bar " n " height=", F_NUM, D_NONE, o, NULL, o ? "(no bar)" : NULL }, { "Bar " n " ends at=", F_NUM, D_NONE, o, NULL, o ? "(no bar)" : NULL }
    [XS_HIST] = { "Histogram", "Histogram", 19, (field_t const[]){
        { "Starts at=", F_NUM, D_NONE, 0, "Starts at: the first bar's left\nedge, then each bar's height\nand right edge", NULL },
        BAR("1", 0), BAR("2", 1), BAR("3", 1), BAR("4", 1), BAR("5", 1), BAR("6", 1),
        { "Total=", F_NUM, D_NONE, 1, "Total: how many there are\n(empty: all the bars' areas)", "(empty: added up)" },
        { "Heights:", F_CHOICE, D_NONE, 0, "Heights: read off the frequency\ndensity, squares counted (fill in\nevery bar), or a table's f", "Frequency density|Squares|Frequencies" },
        { "From=", F_NUM, D_NONE, 1, "From, To: how many, and the\nprobability, between them", "(empty: none)" },
        { "To=", F_NUM, D_NONE, 1, NULL, "(empty: none)" },
        { "Bar 1 wide, cm=", F_NUM, D_NONE, 1, "Drawn on paper: bar 1's width\nand height in cm, for the other\nbars' widths and heights", "(empty: none)" },
        { "Bar 1 high, cm=", F_NUM, D_NONE, 1, NULL, "(empty: none)" } } },
    [XS_HCURVE] = { "Curve on a Histogram", "Curve on a Histogram", 8, (field_t const[]){
        { "Curve y=", F_EXPR, D_NONE, 0, "Curve: the model as printed,\nwith its letter k or its number", NULL },
        { "From x=", F_NUM, D_NONE, 0, "From, To: the curve's own x\nvalues, e.g. 0 to 4", NULL },
        { "To x=", F_NUM, D_NONE, 0, NULL, NULL },
        { "Total=", F_NUM, D_NONE, 0, "Total: how many the histogram\nshows, e.g. 90 patients", NULL },
        { "One x is=", F_NUM, D_NONE, 1, "One x is: 10 when x is in\ntens of hours", "(empty: 1)" },
        { "Find P: from=", F_NUM, D_NONE, 1, "Find P: in the question's own\nunits, e.g. 10 to 30 hours", "(empty: none)" },
        { "to=", F_NUM, D_NONE, 1, NULL, "(empty: none)" },
        ACCROW } },
