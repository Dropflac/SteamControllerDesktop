# Offline check on a saved PuckProbe log with an XInput or HID disconnect.
param([Parameter(Mandatory=$true)][string]$Log)
$ErrorActionPreference='Stop'
$online=@{}
$lost=@{}
$closed=0
foreach($line in Get-Content -LiteralPath $Log) {
    if ($line -match 'HID\[(\d+)\] (read|rearm)Error=') {
        $lost[$Matches[1]]=$true
    } elseif ($line -match 'HID\[(\d+)\] samples=' -and $lost[$Matches[1]]) {
        throw "Samples for a disconnected HID: $line"
    } elseif($line -match 'XI\[(\d+)\] connected=([01])') {
        $id=$Matches[1]
        $on=$Matches[2] -eq '1'
        if(!$on -and $online[$id]) { $closed++ }
        $online[$id]=$on
    } elseif($line -match 'XI\[(\d+)\] samples=' -and !$online[$Matches[1]]) {
        throw "Samples for a disconnected slot: $line"
    }
}
if(!$closed -and !$lost.Count) { throw 'No disconnect in log' }
"PASS: $closed XInput and $($lost.Count) HID disconnect(s), no stale samples."
