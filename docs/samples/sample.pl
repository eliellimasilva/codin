# Perl sample
use strict;
use warnings;

sub greet {
    my ($name) = @_;
    return "Hello, $name!";
}

my @nums = (1..5);
my @even = grep { $_ % 2 == 0 } @nums;
print greet("world"), "\n";
print join(", ", @even), "\n";
