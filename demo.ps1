# Opens one Serial Monitor window per board, side by side, to show the I2C transfer live.
# Run:  powershell -ExecutionPolicy Bypass -File .\demo.ps1
# In each window type a letter and press Enter:
#   S = receiver (slave)   M = sender (master)   I = stop   X = scan bus
# To change direction: type I in both, then S on the other board and M on this one.
# Close a window (or press Ctrl+C) to end it.

$cli   = "C:\Program Files\Arduino CLI\arduino-cli.exe"
$ports = @(
  @{ Port = "COM7"; Name = "TOP board (COM7)" },
  @{ Port = "COM9"; Name = "BOTTOM board (COM9)" }
)

foreach ($p in $ports) {
  $cmd = "`$host.UI.RawUI.WindowTitle = '$($p.Name)'; " +
         "Write-Host '=== $($p.Name) ===  type S (receive), M (send), I (stop), then Enter' -ForegroundColor Cyan; " +
         "& '$cli' monitor -p $($p.Port) --config baudrate=115200 --quiet"
  Start-Process powershell -ArgumentList "-NoExit", "-Command", $cmd
}
