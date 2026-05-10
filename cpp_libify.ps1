param(
    [Parameter(Position=0)][string]$file_name
)

g++ -c ($file_name + ".cpp") -o ($file_name + ".o")
ar rcs ("lib" + $file_name + ".a") ($file_name + ".o")

# g++ -fPIC -c ($file_name + ".cpp") -o ($file_name + ".o")
# g++ -shared -o ("lib" + $file_name + ".so") ($file_name + ".o")