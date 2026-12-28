-- Ada sample
with Ada.Text_IO; use Ada.Text_IO;
procedure Demo is
   Sum : Integer := 0;
begin
   for I in 1 .. 10 loop
      Sum := Sum + I;
   end loop;
   Put_Line ("sum=" & Integer'Image (Sum));
end Demo;
