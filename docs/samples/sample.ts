// TypeScript sample
interface User { id: number; name: string; }

function greet(u: User): string {
    return `Hello, ${u.name}!`;
}

const u: User = { id: 1, name: "Ada" };
console.log(greet(u));
