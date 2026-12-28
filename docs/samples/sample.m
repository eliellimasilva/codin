% MATLAB sample
function greet(name)
    disp(['Hello, ', name, '!']);
end

nums = 1:5;
even = nums(mod(nums, 2) == 0);
disp(even);
