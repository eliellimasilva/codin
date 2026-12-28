{ Pascal sample }
program demo;
var
  i, sum: integer;
begin
  sum := 0;
  for i := 1 to 10 do
    sum := sum + i;
  if sum > 20 then
    writeln('sum=', sum)
  else
    writeln('small');
end.
