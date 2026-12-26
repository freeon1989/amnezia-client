sc stop AmneziaWGTunnel$FreeonVPN
sc delete AmneziaWGTunnel$FreeonVPN
sc stop FreeonVPNSplitTunnel
sc delete FreeonVPNSplitTunnel
taskkill /IM "FreeonVPN-service.exe" /F
taskkill /IM "FreeonVPN.exe" /F
exit /b 0
