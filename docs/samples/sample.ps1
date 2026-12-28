# PowerShell sample
function Get-Greeting {
    param([string]$Name)
    return "Hello, $Name!"
}

$nums = 1..5
$even = $nums | Where-Object { $_ % 2 -eq 0 }
Write-Output (Get-Greeting -Name "world")
Write-Output $even
