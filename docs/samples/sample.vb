' VB sample
Module Program
    Sub Main()
        Dim nums = {1, 2, 3, 4, 5}
        Dim even = From n In nums Where n Mod 2 = 0
        Console.WriteLine("sum=" & even.Sum())
    End Sub
End Module
