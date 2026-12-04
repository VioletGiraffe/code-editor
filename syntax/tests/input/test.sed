#!/bin/sed -f
# Comment line. TODO: an alert
s/foo/bar/g
s|a\|b|[&]\1\n|2w out.txt
1,10s/^\([[:alpha:]]*\) *$/\U\1\E/; 3d
/start/,/end/{
  /^#/!p
  y/abc/xyz/
}
$!N
\%path/to%I,+3 b label
:label
2~3 { =; l 40; q 5 }
/x/a\
appended text\
on two lines
i inserted text (GNU one-liner)
c\
changed
r input.txt
w output.txt
e echo hi
s/x/y/ ; t again
:again
z;F;x;G;H;h;g;D;P
k bad command
