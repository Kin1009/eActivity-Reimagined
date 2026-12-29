/* CG100+: Computer Science > Facts to Learn: what AQA 7517 asks to be described, compared or explained and no tool can work out,
   a page for each topic, short lines in the words that earn the marks. In our own words, from the specification's topics. */
#include "cs.h"
#include <string.h>

#define N_(x) (int)(sizeof x / sizeof *x)

/* a page: lines split by |, a blue one starts with # and one kept as it is (code) with a full stop (the searches look inside: notefind.c) */
static bool page(void)
{
    char const *s = cs_page();
    while(*s) {
        char t[330];
        int n = (int)strcspn(s, "|");
        if(n > 320) n = 320;
        memcpy(t, s, n);
        t[n] = 0;
        if(*t == '#') cs_note("%s", t + 1);
        else if(*t == '.') cs_put(0, t + 1);
        else cs_say("%s", t);
        s += n;
        if(*s == '|') s++;
    }
    return true;
}
#define PAGE(name, text) static char const name[] = text;

PAGE(p_gates, "#Half adder: adds 2 bits|S = A" CS_XOR "B   C = A" CS_DOT "B|#Full adder: adds 2 bits and a carry in|S = A" CS_XOR "B" CS_XOR "Cin|Cout = A" CS_DOT "B+Cin" CS_DOT "(A" CS_XOR "B)|"
    "n full adders in a row, each carry out into the next carry in, add two n-bit numbers|"
    "#Gates, as drawn|AND: flat back, round front. OR: curved back, pointed front. XOR: OR with a second curve behind. NOT: a triangle with a circle at its tip. NAND, NOR: AND, OR with that circle|"
    "#Edge-triggered D-type flip-flop: remembers 1 bit|Inputs: data and clock. On the clock's edge the output takes the value of the data input, and keeps it until the next edge|"
    "#Laws|" CS_BAR "A" CS_DOT "B" CS_END " = " CS_BAR "A" CS_END "+" CS_BAR "B" CS_END "   " CS_BAR "A+B" CS_END " = " CS_BAR "A" CS_END CS_DOT CS_BAR "B" CS_END "|A+A" CS_DOT "B = A   A" CS_DOT "(A+B) = A|A+" CS_BAR "A" CS_END CS_DOT "B = A+B|A" CS_DOT "(B+C) = A" CS_DOT "B+A" CS_DOT "C")
PAGE(p_data, "#Analogue and digital|Analogue: changes continuously and can take any value. Digital: separate values only, with gaps between them|ADC: measures the signal at regular intervals (samples) and codes each measurement in binary. DAC: turns the codes back into a voltage|"
    "Nyquist: sample at least twice the highest frequency, or the sound can't be rebuilt|"
    "#MIDI|Stores event messages, not sound: note on, note off, pitch, velocity (loudness), channel, instrument. Smaller files, notes easy to edit, instrument easy to change, no quality lost; but no voices, and it sounds different on other devices|"
    "#Bitmap and vector|Bitmap: a colour for each pixel. Vector: a list of objects with their properties (centre, radius, fill, line width...)|"
    "Vector: scales with no loss of quality, usually smaller, objects edited one by one. Bitmap: right for photos|"
    "#Metadata|Data about the file: width, height, colour depth, date|"
    "#Fixed or floating point|Floating: a much greater range in the same bits. Fixed: simpler, faster sums, the same precision all through. Normalised: the most precision for the bits, one form for each number|"
    "#ASCII and Unicode|ASCII: 7 bits, 128 characters. Unicode: more bits, so every alphabet and symbol; larger files. The first 128 are the same")
PAGE(p_cpu, "#Fetch|1. MAR takes the PC's value|2. The address bus carries it to memory, the data bus brings the instruction to the MBR; meanwhile PC goes up by 1|3. CIR takes the MBR's value|"
    "#Its parts|Control unit: fetches and decodes instructions, sends the signals that carry them out in order. ALU: sums, comparisons, logic. Clock: a signal that keeps everything in step|"
    "General purpose registers: very fast storage for the values instructions work on and their results; the programmer chooses what each is for|"
    "Status register: a bit for each fact about the last result (zero, negative, carry, overflow); branches look at them|"
    "#Decode, execute|4. The control unit decodes the CIR: opcode and operand|5. Data is fetched if it is needed, the ALU works, the result is stored, the status register is updated|"
    "#Buses|Address bus: which memory location. Data bus: the data or instruction itself. Control bus: signals such as memory read, memory write, clock, interrupt|"
    "I/O controller: between the processor and a device. It turns signals into a form each can use, keeps data until it is wanted, and gives devices one standard way to connect|"
    "#Interrupt|A signal to the processor that something needs its attention now, so the program that is running is suspended|Checked for at the end of each cycle. The registers (volatile environment) are pushed on the stack, the service routine (ISR) runs, the registers are put back and the program goes on|"
    "Saved because the ISR uses the same registers, and would overwrite them|"
    "#Faster|More cores (if the program can be split), more cache (recent data and instructions kept close, fewer slow reads of main memory), faster clock, longer word, wider address bus (more memory) or data bus (more bits at a time)|"
    "#Von Neumann, Harvard|Von Neumann: one memory and bus for instructions and data. Harvard: separate ones, so both are fetched at once, may differ in word length, and a program can't be overwritten; used in embedded systems and signal processors|"
    "#Stored program|Machine code instructions in main memory are fetched and executed one after another by a processor|"
    "#Addressing|Immediate: the operand is the value. Direct: the operand is the address of the value")
PAGE(p_devices, "#Hard disk|Platters spin; an arm moves the head to the track; magnetised spots are 0s and 1s, in tracks and sectors. Large, cheap for each byte, moving parts|"
    "#Solid-state disk|NAND flash: floating-gate transistors trap electrons to hold bits, read and written in pages, erased in blocks; a controller spreads the wear. Fast, low power, silent, no moving parts, dearer|"
    "#Optical disk|One spiral track of pits and lands. A low-power laser is focused on it by a lens; lands reflect it back, the edge of a pit scatters it; a sensor (photodiode) picks up what comes back: a change is 1, no change 0|"
    "The disk spins faster when the head is near the middle, so the track passes at the same speed. Slower and holds less than SSD or the cloud, easily scratched|"
    "#Laser printer|A drum is charged; a laser discharges it where the image goes; toner sticks there; it rolls onto charged paper; heat and pressure fuse it|"
    "#Digital camera|Light through the lens falls on a sensor of photosites (CCD or CMOS); each gives a voltage; an ADC makes it a number; red, green and blue filters (Bayer) give colour|"
    "#Barcode reader|Light is reflected more by white than by black; a photodiode turns it into a voltage, then a digital signal|"
    "#RFID|The reader sends a radio signal; its energy powers a passive tag's coil; the chip sends its data back. No line of sight, many at once, can be written; dearer, privacy")
PAGE(p_soft, "#System software|Operating system (hides the hardware's complexity; shares out processor time, memory, input and output), utilities (backup, compression, defragmenter), libraries, translators|"
    "#Translators|Assembler: assembly to machine code, one to one. Compiler: all at once into object code that runs alone and fast and hides the source. Interpreter: a line at a time, source needed each run, slower, easier to find errors|"
    "Bytecode: a compiler makes it, a virtual machine on each platform runs it, so it is portable|"
    "#Low-level language|Machine code, assembly: controls registers and memory directly, small and fast (it may need fewer instructions than a compiler makes); hard to write, one kind of processor. High-level: like English, one statement is many instructions, portable|"
    "#Imperative|The program says how, step by step. Object-oriented: classes, with inheritance, encapsulation, polymorphism. Functional: functions applied to arguments, no changing state")
PAGE(p_oop, "#Class, object|A class is the pattern: attributes and methods. An object is one made from it (instantiation)|"
    "#Encapsulation|Attributes and methods together in one object, the inside hidden: private (-), public (+), protected (#)|"
    "#Inheritance|A subclass has all of its parent's attributes and methods, and can add or override them: is a|"
    "#Polymorphism|One method name, done in the way of each object's class|"
    "#Association|Has a. Aggregation (empty diamond): the part lives on without the whole. Composition (black diamond): it does not|"
    "#Design|Encapsulate what varies; favour composition over inheritance; program to interfaces, not implementation|"
    "#Subroutines|Parameters pass data in; local variables exist only while it runs. A stack frame holds the return address, parameters and local variables|"
    "#Recursion|A subroutine that calls itself, with a base case that stops it. Too deep: stack overflow|"
    "#Data structures|Static: fixed size, memory may be wasted. Dynamic: grows on the heap, needs pointers. Stack: last in, first out. Queue: first in, first out; circular: the pointers wrap round, no shuffling|"
    "Tree: connected, undirected, no cycles. Rooted: one node is the root")
PAGE(p_sql, "#Read|.SELECT Name, Price|.FROM Product, Sale|.WHERE Product.ID = Sale.ID|.  AND Price < 10|.ORDER BY Price DESC|"
    "#Two tables: always link them (key = foreign key)|ASC smallest first, DESC largest first. Text and dates in quotes. Ranges: AND, or BETWEEN 5 AND 9|"
    "#Change|.INSERT INTO Product (ID, Name)|.  VALUES (7, 'Pen')|.UPDATE Product SET Price = 2|.  WHERE ID = 7|.DELETE FROM Product WHERE ID = 7|"
    "#Make a table|.CREATE TABLE Product (|.  ID INT PRIMARY KEY,|.  Name VARCHAR(30),|.  Price DECIMAL(6,2),|.  Added DATE )|"
    "Key of two fields: PRIMARY KEY (A, B) as a last line|"
    "#Overlapping times: A starts before B ends AND A ends after B starts")
PAGE(p_db, "#Fully normalised|1NF: no repeating groups, every attribute atomic. 2NF: nothing depends on part of a composite key. 3NF: nothing depends on an attribute that is not a key|In short: every attribute depends on the key, the whole key and nothing but the key|"
    "If not: the same data is stored more than once, which wastes space; one copy may be changed and not the other (inconsistent); something can't be added, or is lost, with another record|"
    "#Keys|Primary: identifies each record. Composite: more than one attribute. Foreign: the primary key of another relation, makes the link|"
    "#A design|A relation for each thing that has details of its own, with its key. One-to-many: the key of the one goes in the many as a foreign key. Many-to-many: a relation in between with both keys, together its primary key|"
    "Referential integrity: a foreign key must match a record that exists, so a record can't be deleted while others point to it|"
    "#Two clients at once|An update can be lost. Record locks: nobody else can change it until it is released (may deadlock)|Serialisation: one after another. Timestamp ordering: each transaction gets a timestamp, each record keeps the times of its last read and write, and a transaction that would break the order is stopped. Commitment ordering: by dependency and time|"
    "#Client-server|CRUD: Create, Retrieve, Update, Delete are SQL's INSERT, SELECT, UPDATE, DELETE and HTTP's POST, GET, PUT, DELETE (REST: each resource has its own URL, and the request goes to that URL). The server answers with JSON or XML|"
    "JSON: easier to read, shorter, quicker to parse, easier to make. XML: more flexible")
PAGE(p_big, "#Big Data|Volume: too big for one server. Velocity: streams in and must be answered fast. Variety: structured, unstructured, text, video|"
    "The lack of structure is the hardest part: it doesn't fit rows and columns, so relational databases don't suit|"
    "Spread over many servers, so the processing is too: functional programming fits (immutable data, no state, higher-order functions), as the order doesn't matter|"
    "Machine learning finds the patterns|"
    "#Fact-based model|Each fact holds one piece of information, with a timestamp, never changed or deleted. Graph schema: nodes, edges, properties|"
    "#Ethics and law|Consent and privacy, bias in algorithms, who can see it, how long it is kept, false conclusions, one country's data under another's law; Data Protection, Computer Misuse, Copyright, RIPA|Hard to make and enforce laws: technology changes faster than law, crimes come from other countries, culprits hide (proxies, encryption), evidence is hard to gather")
PAGE(p_net, "#TCP/IP layers|Application: chooses the protocol (HTTP, FTP, SMTP...). Transport: sets up an end-to-end connection, splits the data into segments, adds sequence and port numbers, asks again for lost ones. Network: adds IP addresses, routes. Link: adds MAC addresses, sends on the hardware|"
    "#Packet switching|Each packet has source and destination address, sequence number, checksum, time to live. The receiver checks and puts them in order, asks again for lost ones|"
    "#Router, gateway|A router joins networks: it reads the destination IP address, sends the packet on by the best way now and keeps its routing table up to date. A gateway joins networks that use different protocols and converts between them|"
    "#Protocols, ports|HTTP 80, HTTPS 443: web pages. FTP 20, 21: files. SSH 22: remote login. SMTP 25: sends email. POP3 110, IMAP 143: fetch email from the server|"
    "Well-known port: reserved for one service, so a client knows which one to ask for. Socket: an IP address and a port|"
    "#Topology|Star: a cable each to a central switch; one fails, the others go on; no collisions; if the switch fails, all stop. Logical bus: every device sees the data|"
    "#Client-server, peer-to-peer|Client-server: a central server holds files, accounts, security, backups. Peer-to-peer: all equal, share directly; cheap, simple, for a few|"
    "#Thin client, thick client|Thin: the server does the work; cheap clients, easy to update; needs a fast network and a strong server|"
    "#DHCP, NAT|DHCP gives out addresses from a pool, with mask, DNS server and gateway. A server needs an address that stays the same|"
    "Public address: unique in the world, reached from the Internet. Private: unique only inside its own network, not routed outside; many networks use the same ones|"
    "NAT, out: the router puts its public address and a new port in place of the private ones and notes both in a table. Back: it looks the port up in the table and sends the data to that private address|"
    "Port forwarding: requests from outside come to the router's public address; its table sends those for one port (80 for a web server) to one private address|"
    "#DNS|Turns a domain name into an IP address; a server that doesn't know asks another. A name is a hierarchy, read from the right: top level (uk, com), second level (co, org), organisation, host|"
    "Registries: register names, so that each is unique, and put them in the DNS|"
    "#WebSocket|A full-duplex connection between browser and server that stays open: both can send at any time|"
    "#IPv6|128 bits: IPv4's 32 give too few addresses. Enough for every device to have a public one")
PAGE(p_wifi, "#CSMA/CA with RTS/CTS|1. Listen: is the channel idle?|2. Busy: wait (a random back-off time), listen again|3. Idle: send Request to Send (RTS)|4. The access point answers Clear to Send (CTS); the others hear it and wait|"
    "5. Send the data|6. The receiver sends an acknowledgement (ACK)|7. No CTS or no ACK in time: wait a random time and start again|RTS/CTS solves the hidden node: two that can't hear each other|"
    "#Wireless security|WPA2 encryption, SSID broadcast off, MAC address allow list|"
    "#Serial, parallel|Serial: a bit at a time on one line; no skew or crosstalk, long distances, cheaper. Parallel: several at once on several lines, short distances|"
    "Synchronous: a common clock. Asynchronous: a start bit wakes the receiver and starts its clock, a stop bit gives it time for the next. One character: start bit 0, its bits, the parity bit, stop bit 1")
PAGE(p_sec, "#Simple ciphers|Caesar: only 25 keys, so try them all. Any substitution cipher: a letter always turns into the same letter, so how often each one comes gives it away (frequency analysis)|"
    "#Symmetric encryption|One key for both; the key must be sent, and could be caught|"
    "#Asymmetric encryption|A sends to B: encrypt with B's public key, decrypt with B's private key|"
    "#Digital signature|1. A hashes the message: a digest|2. A encrypts it with A's private key: the signature|3. Sent with the message, all encrypted with B's public key|4. B decrypts with B's private key, the signature with A's public key|5. B hashes the message: the same digest shows it came from A and was not changed|"
    "Certificate: an authority says whose public key it is|"
    "#Firewall|Packet filtering: blocks by address, port or protocol. Stateful inspection: looks at the contents and the connection. Proxy server: goes between, hides addresses, keeps a log|"
    "#Malware|Virus: attaches to a file, spreads when it runs. Worm: spreads by itself through a network. Trojan: looks useful, isn't|"
    "Against it: anti-virus, software kept up to date, firewall, downloads only from known sources with their signature checked, email filtered, macros off, few access rights, users trained")
PAGE(p_num, "#Number sets|Natural: 0, 1, 2, 3... Integer: whole, below 0 too. Rational: a fraction of two integers. Irrational: not a fraction (root 2, pi). Real: any real-world quantity, rational or irrational. Ordinal: a place in an order (1st, 2nd)|Natural numbers count, real numbers measure|"
    "#Functions|f: A " CS_ARROW " B. A is the domain: the set the inputs come from. B is the co-domain: the set the outputs are chosen from; not all of it need be used|"
    "First-class object: can be an argument, be given back by a function, be kept in a variable. Higher-order function: takes or gives back a function|"
    "Partial application: some arguments given, the result is a function that takes the rest. Composition: one function, then another on its result|"
    "#What goes wrong with floating point|Rounding error: can't be stored exactly in the bits there are. Underflow: so close to 0 that 0 is stored. Overflow: too large for the bits there are|"
    "In the same bits: more precise with bits moved from the exponent to the mantissa, a larger range the other way")

static cs_tool_t const tools[] = {
    { "Adders, Flip-Flop, Laws", "Adders, Flip-Flop", "half adder full adder d-type flip flop identities laws of boolean algebra", 0, NULL, page, .page = p_gates, .list = "Adders, Flip-Flop" },
    { "Sound, Images, Coding", "Sound, Images", "midi nyquist analogue digital adc dac vector graphics bitmap metadata unicode", 0, NULL, page, .page = p_data, .list = "Sound, Images" },
    { "Numbers, Functions", "Numbers, Functions", "natural integer rational irrational real ordinal number sets domain co-domain codomain first class object higher order partial application composition rounding error underflow overflow", 0, NULL, page, .page = p_num },
    { "Processor", "Processor", "fetch execute cycle registers mar mbr cir pc interrupt cache von neumann harvard stored program control bus io controller immediate direct addressing", 0, NULL, page, .page = p_cpu },
    { "Storage, Devices", "Storage, Devices", "hard disk ssd solid state optical laser printer digital camera barcode rfid secondary storage", 0, NULL, page, .page = p_devices },
    { "Software, Translators", "Software", "operating system utility compiler interpreter assembler bytecode high level language", 0, NULL, page, .page = p_soft, .list = "Software" },
    { "Programming, OOP", "Programming", "object oriented class inheritance polymorphism encapsulation aggregation composition recursion stack frame static dynamic queue", 0, NULL, page, .page = p_oop },
    { "SQL", "SQL", "sql select from where insert update delete create table query database", 0, NULL, page, .page = p_sql },
    { "Databases", "Databases", "database normalisation normalised primary foreign key entity relationship crud rest json xml record lock", 0, NULL, page, .page = p_db },
    { "Big Data, Ethics", "Big Data", "big data volume velocity variety fact based model ethical legal moral", 0, NULL, page, .page = p_big },
    { "Networks, Internet", "Networks", "tcp ip stack protocol packet switching router topology star bus client server peer thin client dhcp nat dns ipv6 gateway port smtp pop3 imap http ftp ssh url domain name registry websocket socket", 0, NULL, page, .page = p_net },
    { "WiFi, Transmission", "WiFi", "csma ca rts cts wireless wifi ssid serial parallel synchronous asynchronous start bit stop bit", 0, NULL, page, .page = p_wifi },
    { "Security, Encryption", "Security", "symmetric asymmetric encryption public private key digital signature certificate firewall virus worm trojan", 0, NULL, page, .page = p_sec, .list = "Security" },
};
cs_topic_t const cs_facts = { "Facts to Learn", N_(tools), tools };
CS_KEEP(cs_facts);
PART_KEEP(cs_facts_notes) = { tools, N_(tools), sizeof *tools, .texts = 1, .text = { offsetof(cs_tool_t, page) }, .raw = 2 };
