param(
    [Parameter(Mandatory)]
    [ValidateSet('mp', 'zm')]
    [string]$Mode
)

$ErrorActionPreference = 'Stop'
$PSNativeCommandUseErrorActionPreference = $true
$game = Join-Path $env:RUNNER_TEMP "t6-$Mode"
$results = Join-Path (Get-Location) 'audit-results'
$exe = Join-Path $game "t6$Mode.exe"
$base = 'https://r2.houseofkublai.com/bo2/DUMP'
New-Item -ItemType Directory -Path $game, $results -Force | Out-Null
python tools/fetch_originals.py "t6${Mode}_msstore" $game --only exe
Rename-Item (Join-Path $game "t6${Mode}_msstore.exe") "t6$Mode.exe"
Copy-Item "audit-runtime/$Mode/*.dll" $game

$zones = @('code_pre_gfx', 'code_post_gfx', 'common', 'patch', "code_pre_gfx_$Mode",
    "code_post_gfx_$Mode", "common_$Mode", "patch_$Mode", "ui_$Mode", "patch_ui_$Mode")
$english = @('code_post_gfx', 'common', 'patch', "code_post_gfx_$Mode", "common_$Mode",
    "patch_$Mode", "ui_$Mode", "patch_ui_$Mode")
if ($Mode -eq 'mp') {
    $zones += @('common_patch_mp', 'faction_fbi_mp', 'faction_pmc_mp', 'mp_la')
    $english += @('faction_fbi_mp', 'faction_pmc_mp', 'mp_la')
}
$assets = @('binkw64.dll', 'XCurl.dll', 'MicrosoftGame.config', 'codlogo.bmp',
    'localization_en.txt', 'zone/all/base.ipak', 'zone/english/en_base.ipak')
$assets += $zones | ForEach-Object { "zone/all/$_.ff" }
$assets += $english | ForEach-Object { "zone/english/en_$_.ff" }
# The Windows game treats a missing startup sound bank as fatal.
$soundBanks = @('cmn_root.all.sabl', 'cmn_root.all.sabs', 'cmn_root.english.sabs')
$soundBanks += @(
    'spl_cinematics.all.sabs',
    'spl_cinematics.english.sabs',
    'spl_code_post_gfx.all.sabl',
    'spl_code_post_gfx.all.sabs',
    'spl_code_post_gfx.english.sabs'
)
if ($Mode -eq 'mp') {
    $soundBanks += @(
        'mpl_code_post_gfx.all.sabl',
        'mpl_code_post_gfx.all.sabs',
        'mpl_code_post_gfx.english.sabs',
        'mpl_common.all.sabl',
        'mpl_common.all.sabs',
        'mpl_common.english.sabs',
        'mpl_la.all.sabl',
        'mpl_la.all.sabs',
        'mpl_patch.all.sabl',
        'mpl_patch.all.sabs',
        'mpl_vox_multi_team.english.sabs'
    )
} else {
    $soundBanks += @(
        'zmb_code_post_gfx.all.sabs',
        'zmb_common.all.sabl',
        'zmb_common.all.sabs',
        'zmb_common.english.sabl',
        'zmb_common.english.sabs',
        'zmb_patch.all.sabl',
        'zmb_patch.all.sabs',
        'zmb_patch_ui.all.sabs'
    )
}
$assets += $soundBanks | ForEach-Object { "sound/$_" }
foreach ($asset in $assets) {
    $destination = Join-Path $game $asset
    New-Item -ItemType Directory -Force -Path (Split-Path $destination) | Out-Null
    curl.exe --fail --silent --show-error --location --retry 2 --max-time 600 "$base/$asset" --output $destination
}

function Get-AuditFields($event) {
    $fields = [ordered]@{}
    foreach ($field in ([xml]$event.ToXml()).Event.EventData.Data) {
        if ($field -is [System.Xml.XmlElement]) {
            $fields[$field.GetAttribute('Name')] = $field.InnerText
        }
    }
    return $fields
}

function Get-IdentityServices {
    Get-CimInstance -ClassName Win32_Service -Filter @"
Name LIKE 'Xbl%' OR Name LIKE 'Xbox%' OR Name LIKE 'GamingServices%' OR Name LIKE 'GamePlatform%' OR
Name LIKE 'TokenBroker%' OR Name LIKE 'wlidsvc%' OR Name LIKE 'MicrosoftAccount%' OR Name LIKE 'ClipSVC%'
"@ | Select-Object Name, State, ProcessId
}

function Get-LiveIdEndpointHosts($event) {
    foreach ($field in ([xml]$event.ToXml()).Event.EventData.Data) {
        if ($field -isnot [System.Xml.XmlElement]) { continue }
        $value = $field.InnerText
        $name = $field.GetAttribute('Name')
        if ($name -match '^(Host(Name)?|ServerName|DestinationHost|TargetHost)$' -and
            $value -match '^[a-z0-9.-]+(:[0-9]+)?$') {
            $value = "https://$value"
        } elseif (($name -and $name -notmatch '^(Url|Uri|RequestUrl|RequestUri|FullUrl|Endpoint|EndpointUrl)$') -or
            $value -notmatch '^https?://') {
            continue
        }
        $uri = $null
        if ([uri]::TryCreate($value, [UriKind]::Absolute, [ref]$uri) -and
            $uri.HostNameType -ne [UriHostNameType]::Unknown -and !$uri.UserInfo) {
            $uri.IdnHost
        }
    }
}

$rule = "T6 outbound audit $Mode"
$session = "T6ServiceAudit-$Mode"
$trace = Join-Path $env:RUNNER_TEMP "$session.etl"
$dnsProvider = 'Microsoft-Windows-DNS-Client'
$providers = @(
    'Microsoft-Windows-XboxLive-AuthManager', 'Microsoft-Windows-XboxLive',
    'Microsoft-Windows-XboxLiveCore', 'Microsoft-Windows-Xbox-Identity-Provider',
    'Microsoft-Windows-GamingServices', 'Microsoft-Windows-GamePlatformServices', 'Microsoft-Windows-GameRuntime',
    'Microsoft-Windows-AAD', 'Microsoft-Windows-WebAuth', 'Microsoft-Windows-TokenBroker',
    'Microsoft-Windows-LiveId', 'Microsoft-Windows-WinHttp', 'Microsoft-Windows-WinINet'
)
$client = $null
$launched = $null
$auditStarted = $false
$services = [ordered]@{ before = @(); during = @(); after = @() }
$runtimeServices = @{}
$modules = [System.Collections.Generic.HashSet[string]]::new([System.StringComparer]::OrdinalIgnoreCase)
$observationSeconds = 150
try {
    # Block direct non-loopback traffic from the game on the disposable runner. Both allowed and blocked attempts are audited.
    auditpol.exe /set '/subcategory:Filtering Platform Connection' /success:enable /failure:enable
    $ipv4 = @('1.0.0.0/8', '2.0.0.0/7', '4.0.0.0/6', '8.0.0.0/5', '16.0.0.0/4',
        '32.0.0.0/3', '64.0.0.0/3', '96.0.0.0/4', '112.0.0.0/5', '120.0.0.0/6',
        '124.0.0.0/7', '126.0.0.0/8', '128.0.0.0/2', '192.0.0.0/3', '224.0.0.0/4')
    $ipv6 = @('2000::/3', 'fc00::/7', 'fe80::/10', 'ff00::/8', '64:ff9b::/96', '64:ff9b:1::/48')
    foreach ($program in @($exe)) {
        foreach ($addresses in @($ipv4, $ipv6)) {
            Write-Host "Installing outbound audit rule for $program ($($addresses[0]))"
            New-NetFirewallRule -DisplayName $rule -Direction Outbound -Action Block -Program $program -RemoteAddress $addresses | Out-Null
        }
    }

    $registeredProviders = @(logman.exe query providers | ForEach-Object {
        if ($_ -match '^\s*(.+?)\s+\{[0-9a-f-]{36}\}\s*$') { $Matches[1] }
    })
    $providers = @($providers + @($registeredProviders | Where-Object {
        $_ -match 'Xbox|XblAuth|GamingServices|GamePlatform|GameRuntime|GameSave|Microsoft-Account|WebAuth|TokenBroker|LiveId'
    }) | Sort-Object -Unique)
    $enabledProviders = @($dnsProvider) + @($providers | Where-Object { $_ -in $registeredProviders })
    @{
        enabled = $enabledProviders
        unavailable = @($providers | Where-Object { $_ -notin $enabledProviders })
    } | ConvertTo-Json | Set-Content (Join-Path $results 'windows-providers.json')
    $providerFile = Join-Path $env:RUNNER_TEMP "$session-providers.txt"
    $enabledProviders | ForEach-Object { "$_ 0xffffffffffffffff 5" } |
        Set-Content -LiteralPath $providerFile -Encoding ascii
    logman.exe start $session -pf $providerFile -o $trace -ets
    $auditStarted = $true
    $begin = Get-Date
    $services.before = @(Get-IdentityServices)
    Start-Sleep -Seconds 5

    # Record background Windows service activity before the ordinary game launch.
    $baselineStarted = Get-Date
    $deadline = $baselineStarted.AddSeconds($observationSeconds)
    while ((Get-Date) -lt $deadline) {
        foreach ($identityService in Get-IdentityServices) {
            $key = "$($identityService.Name)/$($identityService.ProcessId)/$($identityService.State)"
            $runtimeServices[$key] = $identityService
        }
        Start-Sleep -Seconds 2
    }

    $launched = Get-Date
    $client = Start-Process -FilePath $exe -WorkingDirectory $game -PassThru
    $clientPid = $client.Id
    $deadline = $launched.AddSeconds($observationSeconds)
    $windowTitle = ''
    while (-not $client.HasExited -and (Get-Date) -lt $deadline) {
        $client.Refresh()
        if ($client.MainWindowTitle) { $windowTitle = $client.MainWindowTitle }
        foreach ($module in $client.Modules) {
            [void]$modules.Add($module.ModuleName)
        }
        foreach ($identityService in Get-IdentityServices) {
            $key = "$($identityService.Name)/$($identityService.ProcessId)/$($identityService.State)"
            $runtimeServices[$key] = $identityService
        }
        Start-Sleep -Seconds 2
    }
    $client.Refresh()
    @{
        phase = 'default launch and unattended runtime'
        captureStartedUtc = $begin.ToUniversalTime().ToString('o')
        baselineStartedUtc = $baselineStarted.ToUniversalTime().ToString('o')
        baselineSeconds = [int]($launched - $baselineStarted).TotalSeconds
        launchedUtc = $launched.ToUniversalTime().ToString('o')
        observedSeconds = [int]((Get-Date) - $launched).TotalSeconds
        windowTitle = $windowTitle
        processId = $clientPid
        exited = $client.HasExited
        exitCode = if ($client.HasExited) { $client.ExitCode } else { $null }
    } | ConvertTo-Json | Set-Content (Join-Path $results 'observation.json')
} finally {
    if ($client -and -not $client.HasExited) {
        [void]$client.CloseMainWindow()
        if (-not $client.WaitForExit(5000)) { $client.Kill(); $client.WaitForExit() }
    }
    if ($auditStarted) {
        Start-Sleep -Seconds 5
        $end = Get-Date
        logman.exe stop $session -ets
        $services.after = @(Get-IdentityServices)
    }
    Get-NetFirewallRule -DisplayName $rule -ErrorAction SilentlyContinue | Remove-NetFirewallRule
    Get-ChildItem $game -Filter 't6_enhanced*.log' | Copy-Item -Destination $results
    if ($launched) {
        $gameName = [regex]::Escape("t6$Mode.exe")
        $crashes = @(try {
            Get-WinEvent -FilterHashtable @{ LogName = 'Application'; Id = 1000, 1001; StartTime = $launched } |
                Where-Object { $_.Message -match $gameName } |
                Select-Object TimeCreated, Id, ProviderName, Message
        } catch {
            if ($_.FullyQualifiedErrorId -notlike 'NoMatchingEventsFound,*') { throw }
        })
        ConvertTo-Json -InputObject $crashes -Depth 4 |
            Set-Content (Join-Path $results 'application-crashes.json')
        $crashes | ForEach-Object { Write-Host $_.Message }
    }
}

$services.during = @($runtimeServices.Values | Sort-Object Name, ProcessId, State)
$observedServices = $services.before + $services.during + $services.after
$servicePids = @($observedServices |
    Where-Object ProcessId -gt 0 | Select-Object -ExpandProperty ProcessId -Unique)
$liveIdPids = @($observedServices | Where-Object { $_.Name -eq 'wlidsvc' -and $_.ProcessId -gt 0 } |
    Select-Object -ExpandProperty ProcessId -Unique)
ConvertTo-Json -InputObject $services -Depth 5 | Set-Content (Join-Path $results 'windows-identity-services.json')
$sampledModules = @($modules | Sort-Object)
ConvertTo-Json -InputObject $sampledModules | Set-Content (Join-Path $results 'sampled-game-modules.json')
$identityModules = @($sampledModules | Where-Object {
    $_ -match 'xbox|xgameruntime|gamingservices|gameplatform|tokenbroker|wlid|webauth|winhttp|wininet|xcurl'
})
ConvertTo-Json -InputObject $identityModules | Set-Content (Join-Path $results 'identity-modules.json')

$programs = '\\(t6mp|t6zm|t6_demonware|GamingServices\w*|GamePlatform\w*|Xbox\w*|GameBar\w*)\.exe$'
$wfp = @(try {
    Get-WinEvent -FilterHashtable @{ LogName = 'Security'; Id = 5156, 5157; StartTime = $begin; EndTime = $end } | ForEach-Object {
        $fields = Get-AuditFields $_
        if ($fields.Application -match $programs -or $fields.ProcessID -in $servicePids) {
            [ordered]@{ time = $_.TimeCreated.ToUniversalTime().ToString('o'); eventId = $_.Id; fields = $fields }
        }
    }
} catch {
    if ($_.FullyQualifiedErrorId -notlike 'NoMatchingEventsFound,*') { throw }
})
ConvertTo-Json -InputObject $wfp -Depth 6 | Set-Content (Join-Path $results 'connections.json')

$vendorDomains = '(demonware\.net|xboxlive\.com|xboxservices\.com|xbox\.com|gamingservices\.microsoft\.com|login\.live\.com|login\.microsoftonline\.com|msauth\.net|msftauth\.net|activision\.com|callofduty\.com)'
$dns = [System.Collections.Generic.List[object]]::new()
$authEvents = [System.Collections.Generic.List[object]]::new()
$liveIdEndpoints = [System.Collections.Generic.List[object]]::new()
Get-WinEvent -Path $trace -Oldest | ForEach-Object {
    $entry = [ordered]@{ time = $_.TimeCreated.ToUniversalTime().ToString('o'); eventId = $_.Id
        processId = $_.ProcessId; provider = $_.ProviderName }
    if ($_.ProviderName -eq $dnsProvider) {
        $fields = Get-AuditFields $_
        if ($_.ProcessId -eq $clientPid -or $_.ProcessId -in $servicePids -or ($fields.Values -join ' ') -match $vendorDomains) {
            $entry.fields = $fields
            $dns.Add($entry)
        }
    } elseif ($_.ProviderName -notin @('Microsoft-Windows-WinHttp', 'Microsoft-Windows-WinINet') -or
        $_.ProcessId -eq $clientPid -or $_.ProcessId -in $servicePids) {
        # Event metadata identifies providers and processes without exposing account data.
        $entry.activityId = $_.ActivityId
        $entry.relatedActivityId = $_.RelatedActivityId
        $authEvents.Add($entry)
        if ($_.ProcessId -in $liveIdPids -and
            $_.ProviderName -in @('Microsoft-Windows-LiveId', 'Microsoft-Windows-WinHttp', 'Microsoft-Windows-WinINet')) {
            foreach ($endpointHost in @(Get-LiveIdEndpointHosts $_ | Sort-Object -Unique)) {
                $liveIdEndpoints.Add([ordered]@{
                    time = $entry.time
                    processId = $entry.processId
                    provider = $entry.provider
                    eventId = $entry.eventId
                    activityId = $entry.activityId
                    destinationHost = $endpointHost
                })
            }
        }
    }
}
ConvertTo-Json -InputObject $dns -Depth 6 | Set-Content (Join-Path $results 'dns.json')
ConvertTo-Json -InputObject $authEvents -Depth 5 | Set-Content (Join-Path $results 'windows-auth-events.json')
ConvertTo-Json -InputObject $liveIdEndpoints -Depth 5 | Set-Content (Join-Path $results 'windows-live-id-endpoints.json')

Write-Host "Captured $($wfp.Count) connection events and $($dns.Count) DNS events in scope."
Write-Host "Decoded $($liveIdEndpoints.Count) Live ID hostname observations."
$authEvents | Group-Object { $_.provider } | ForEach-Object { Write-Host "$($_.Name) emitted $($_.Count) events." }
Get-Content (Join-Path $results 'observation.json') | Write-Host
$identityModules | ForEach-Object { Write-Host "Observed module $_" }

$loaderActive = Get-ChildItem $results -Filter 't6_enhanced*.log' |
    Select-String -Pattern 'enhanced build active' -Quiet
if (-not $loaderActive) { throw 'The default launch did not activate the Enhanced loader' }

$observation = Get-Content (Join-Path $results 'observation.json') -Raw | ConvertFrom-Json
if ($observation.exited -or -not $observation.windowTitle) {
    throw 'The default startup did not keep a game window open through the observation interval'
}

# Security events 5156 and 5157 report allowed and blocked connections respectively.
# The event payload uses %%14593 for outbound, regardless of the runner display language.
$gameOutbound = @($wfp | Where-Object {
    $_.fields.ProcessID -eq [string]$clientPid -and $_.fields.Direction -eq '%%14593'
})
$external = @($gameOutbound | Where-Object {
    $address = $null
    if (-not [System.Net.IPAddress]::TryParse([string]$_.fields.DestAddress, [ref]$address)) {
        return $true
    }
    if ($address.IsIPv4MappedToIPv6) { $address = $address.MapToIPv4() }
    return -not [System.Net.IPAddress]::IsLoopback($address)
})
ConvertTo-Json -InputObject $external -Depth 6 |
    Set-Content (Join-Path $results 'external-game-attempts.json')
if ($external.Count -gt 0) {
    throw "Default startup attempted $($external.Count) non-loopback connections. See external-game-attempts.json."
}
$allowedLocal = @($gameOutbound | Where-Object { $_.eventId -eq 5156 })
if ($allowedLocal.Count -eq 0) {
    throw 'No game outbound events were captured, so the audit cannot validate the local connection'
}

# DNS can be serviced by Windows on the caller's behalf, before a socket
# connection attributed to the game appears in the filtering log.
$externalDns = @($dns | Where-Object {
    if ($_.processId -ne $clientPid -or -not $_.fields.QueryName -or $_.eventId -ne 3006) {
        return $false
    }
    $name = ([string]$_.fields.QueryName).TrimEnd('.')
    $knownLocal = $name -eq 'localhost' -or $name -eq $env:COMPUTERNAME
    return -not ($knownLocal -and $_.fields.IsNetworkQuery -eq '0')
})
ConvertTo-Json -InputObject $externalDns -Depth 6 |
    Set-Content (Join-Path $results 'external-game-dns.json')
if ($externalDns.Count -gt 0) {
    throw "Default startup made $($externalDns.Count) non-local DNS observations. See external-game-dns.json."
}
