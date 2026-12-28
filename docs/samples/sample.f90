! Fortran sample
program demo
  implicit none
  integer :: i, sum
  sum = 0
  do i = 1, 10
    sum = sum + i
  end do
  if (sum > 20) then
    print *, "sum=", sum
  else
    print *, "small"
  end if
end program demo
