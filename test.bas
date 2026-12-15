10 x = 42
20 y = 3.14
30 s = "hello"
40 b = x

50 a1 = 1 + 2 * 3
60 a2 = (1 + 2) * 3
70 a3 = 10 \ 3
80 a4 = 10 MOD 3
90 a5 = 2 ^ 3
100 a6 = 10 / 4

110 c1 = (x = y)
120 c2 = (x <> y)
130 c3 = (x <= y)
140 c4 = (x >= y)
150 c5 = (x < y)
160 c6 = (x > y)

170 l1 = (x > 0) AND (y > 0)
180 l2 = (x > 0) OR (y > 0)
190 l3 = NOT (x > 0)
200 p1 = x & y
210 p2 = x | y
220 p3 = x XOR y
230 p4 = ~x

240 sh1 = x « 2
250 sh2 = x » 2
260 sh3 = x »> 2

270 z = 1
280 z += 2
290 z -= 1
300 z *= 3
310 z /= 2
320 z \= 2
330 z MOD= 5
340 z ^= 2

350 g1 = (1 + 2)
360 g2 = (integer)x
370 g3 = foo(1, 2)
380 g4 = bar()

390 u1 = -x
400 u2 = ++x
410 u3 = x++
420 u4 = --x
430 u5 = x--

440 IF x = 1 THEN
450   y = 2
460 ELSE
470   y = 3
480 END IF

490 IF x = 1 THEN y = 2 ELSE y = 3

500 WHILE x < 10
510   x = x + 1
520 WEND

530   if x = 1 then
540       y = 2
550   end if
560   while x < 5
570       x = x + 1
580   wend

590 s = "a" + "b"

600 FOR i = 1 TO 5
610   x = x + i
620 NEXT
630 SUB foo(a)
640   y = a * 2
650 END SUB
660 RETURN 0

670 FOR i = 1 TO 10 STEP 2
680   x = x + i
690 NEXT