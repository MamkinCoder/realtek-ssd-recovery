$ErrorActionPreference = 'Stop'
$disks = Get-Disk | Select-Object Number, FriendlyName, FirmwareVersion, BusType, Size, OperationalStatus, IsBoot, IsSystem, IsOffline, IsReadOnly
$controllers = Get-PnpDevice -PresentOnly | Where-Object { $_.InstanceId -like 'PCI\VEN_10EC&DEV_5765*' } | Select-Object FriendlyName, Status, Class
[pscustomobject]@{
    Controllers = @($controllers)
    Disks = @($disks)
} | ConvertTo-Json -Depth 4
