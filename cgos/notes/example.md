ref: 0
group: How notes are written
find: example

# Every Kind of Drawing

This page is not part of a subject. It has one of each kind, for whoever writes notes: docs/NOTES.md.

## Labels that can be covered
```fig 150
shape 60 70 90 25 150 18 200 40 215 85 180 125 110 132 70 110 fill:green green
circle 145 75 24 fill:purple purple
circle 150 72 7 full:purple
ell 95 58 14 7 30 fill:red red
curve 86 56 91 62 96 54 101 61 105 58 red thin
label 250 30 158 60 "Nucleus"
label 250 60 152 73 "Nucleolus"
label 250 100 212 90 "Cell membrane"
label 48 14 92 54 "Mitochondrion" c
```

## Curly arrows
```fig 100
text 40 50 "HO" r bold
text 42 50 ":⁻" l bold
text 120 50 "C" c bold
line 128 50 158 50
text 168 50 "Br" c bold
line 120 41 120 22
line 120 59 120 78
step 2-
curly 52 46 112 46 14 red
step 3-
curly 143 48 166 40 14 red
step 1
cap The lone pair is on the oxygen.
step 2
cap It attacks the δ+ carbon.
step 3
cap The C–Br bond breaks. **Both** electrons go to Br.
```

## A circuit
```fig 110
line 30 90 30 20 100 20
box 100 12 44 16
text 122 4 "R₁" c
line 144 20 210 20
circle 224 20 13
text 224 20 "A" c bold
line 237 20 300 20 300 90 180 90
line 180 78 180 102
line 172 84 172 96 thick
line 172 90 30 90
dot 60 20
dot 184 20
line 60 20 60 55 109 55
circle 122 55 13
text 122 55 "V" c bold
line 135 55 184 55 184 20
arrow 270 32 270 70 blue
text 278 50 "I" l blue bold
```

## Forces
```fig 130
poly 20 115 220 115 220 35 fill:grey
poly 108 66 144 51.6 135 29 99 43 fill:blue
arrow 121 58 121 118 red thick
text 126 112 "W" l red bold
arrow 121 58 99 3 green thick
text 92 12 "R" r green bold
arrow 140 40 175 26 purple thick
text 180 24 "F" l purple bold
arc 20 115 34 0 21.8
text 60 107 "θ"
text 236 40 "F − W sin θ = ma"
text 236 60 "R = W cos θ"
math 236 100 "W=mg"
```

## A graph with an area
```fig 130
slider B 2 0.5 3 0.5 "Upper limit"
view 40 14 230 116 0 4 0 9
axes "x" "y"
plot x^2/2+1 0 B fill:blue blue
plot x^2/2+1 0 3.8 blue
tick x B "b"
view
num 250 60 "Area = " B^3/6+B 3
```

## A network, step by step
```fig 130
size 12
node A 30 65
node B 110 20
node C 110 110
node D 200 65
step 2-
mark A full:blue
step 3-
mark C AC full:green green
step
edge A B "4"
edge A C "2"
edge B C "1"
edge B D "5"
edge C D "8"
nodes
grid 240 20 22 34 34 34
row "" "A" "B" bold fill:blue
row "1" "0" "4"
step 3-
row "2" "0" "3" fill:green
step 1
cap Start at A.
step 2
cap A is final. Its neighbours get 4 and 2.
step 3
cap C is nearest (2). Through it B is 3, less than 4.
```

## A table
| Mitosis | Meiosis |
|---|---|
| one division | two divisions |
| two cells, the same | four cells, all **different** |

## Code
```code
FOR i ← 0 TO LEN(a) - 1
  IF a[i] > max THEN
    max ← a[i]
  ENDIF
ENDFOR
```

## Maths
A matrix times a column: $[[1,2],[0,3]][[x],[y]]=[[x+2y],[3y]]$, its determinant $det([[a,b],[c,d]])=ad-bc$.
$bar(A·B)=bar(A)+bar(B)$, $bar(x)=sum(x_i,i,1,n)/n$, $ddot(x)=-ω^2x$, $vec(r)=vec(a)+λvec(b)$, $u_(n+1)=2u_n$
$$lim(h→0,(f(x+h)-f(x))/h)=f'(x)$$ given
$$P(A|B)=P(A∩B)/P(B)$$ learn

| f(x) | f'(x) |
|---|---|
| $sin(kx)$ | $kcos(kx)$ |
| $tan(x)$ | $1/cos(x)^2$ |
| P(A\|B) | not a formula |

|x| = 2 at the start of a line is words, not a table.
