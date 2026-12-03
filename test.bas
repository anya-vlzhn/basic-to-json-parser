10 LET math1 = 5 + 3 * 2
20 LET math2 = (math1 + 10) / 2
30 LET logic1 = math1 > 10 && math2 < 50
40 LET bitwise1 = 5 & 3
50 LET ptr1 = &math1
60 LET deref1 = *ptr1
70 LET result = math1 > 5 ? 100 : 200
80 LET casted = (real) math1
90 LET funcRes = MyFunc(math1, math2)

100 IF math1 > 5 THEN
110     LET check = 1
120     IF math2 < 20 THEN
130         LET inner = 999
140     ELSE
150         LET inner = 888
160     ENDIF
170 ELSE
180     LET check = 0
190 ENDIF

200 WHILE math1 < 20
210     LET math1 = math1 + 1
220     IF math1 == 15 THEN
230         LET check = 55
240     ENDIF
250 WEND