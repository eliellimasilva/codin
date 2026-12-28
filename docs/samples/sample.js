// JavaScript sample
function greet(name) {
    const msg = `Hello, ${name}!`;
    return msg;
}

const nums = [1, 2, 3, 4];
const even = nums.filter(n => n % 2 === 0);
console.log(greet("world"), even);
