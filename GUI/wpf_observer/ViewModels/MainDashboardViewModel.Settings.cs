using System;
using System.Collections.ObjectModel;
using System.Globalization;
using System.Linq;
using System.Net;
using wpf_observer.Commands;
using wpf_observer.Properties;
using wpf_observer.Services;

namespace wpf_observer.ViewModels
{
    public partial class MainDashboardViewModel
    {
        public ObservableCollection<string> SupportedLanguages { get; } = new ObservableCollection<string>
        {
            "\uD55C\uAD6D\uC5B4",
            "English"
        };

        private bool _isSettingsOpen;
        private string _selectedLanguage;
        private string _radarProcessorSignalIp;
        private string _radarReceiverIp;
        private string _radarReceiverPort;
        private string _processorReceiverPort;
        private string _signalGeneratorControlPort;
        private string _kalmanMeasurementNoiseText;
        private string _kalmanProcessNoisePositionText;
        private string _kalmanProcessNoiseVelocityText;
        private string _kalmanPredictionHoldSecondsText;
        private string _settingsStatusMessage;

        public bool IsSettingsOpen
        {
            get => _isSettingsOpen;
            set
            {
                if (_isSettingsOpen == value)
                    return;

                _isSettingsOpen = value;
                OnPropertyChanged();
            }
        }

        public string SelectedLanguage
        {
            get => _selectedLanguage;
            set
            {
                if (_selectedLanguage == value)
                    return;

                _selectedLanguage = value;
                OnPropertyChanged();
                RaiseLocalizationChanged();
            }
        }

        public string RadarProcessorSignalIp
        {
            get => _radarProcessorSignalIp;
            set
            {
                if (_radarProcessorSignalIp == value)
                    return;

                _radarProcessorSignalIp = value;
                OnPropertyChanged();
            }
        }

        public string RadarReceiverIp
        {
            get => _radarReceiverIp;
            set
            {
                if (_radarReceiverIp == value)
                    return;

                _radarReceiverIp = value;
                OnPropertyChanged();
            }
        }

        public string RadarReceiverPort
        {
            get => _radarReceiverPort;
            set
            {
                if (_radarReceiverPort == value)
                    return;

                _radarReceiverPort = value;
                OnPropertyChanged();
            }
        }

        public string ProcessorReceiverPort
        {
            get => _processorReceiverPort;
            set
            {
                if (_processorReceiverPort == value)
                    return;

                _processorReceiverPort = value;
                OnPropertyChanged();
            }
        }

        public string SignalGeneratorControlPort
        {
            get => _signalGeneratorControlPort;
            set
            {
                if (_signalGeneratorControlPort == value)
                    return;

                _signalGeneratorControlPort = value;
                OnPropertyChanged();
            }
        }

        public string KalmanMeasurementNoiseText
        {
            get => _kalmanMeasurementNoiseText;
            set
            {
                if (_kalmanMeasurementNoiseText == value)
                    return;

                _kalmanMeasurementNoiseText = value;
                OnPropertyChanged();
            }
        }

        public string KalmanProcessNoisePositionText
        {
            get => _kalmanProcessNoisePositionText;
            set
            {
                if (_kalmanProcessNoisePositionText == value)
                    return;

                _kalmanProcessNoisePositionText = value;
                OnPropertyChanged();
            }
        }

        public string KalmanProcessNoiseVelocityText
        {
            get => _kalmanProcessNoiseVelocityText;
            set
            {
                if (_kalmanProcessNoiseVelocityText == value)
                    return;

                _kalmanProcessNoiseVelocityText = value;
                OnPropertyChanged();
            }
        }

        public string KalmanPredictionHoldSecondsText
        {
            get => _kalmanPredictionHoldSecondsText;
            set
            {
                if (_kalmanPredictionHoldSecondsText == value)
                    return;

                _kalmanPredictionHoldSecondsText = value;
                OnPropertyChanged();
            }
        }

        public string SettingsStatusMessage
        {
            get => _settingsStatusMessage;
            set
            {
                if (_settingsStatusMessage == value)
                    return;

                _settingsStatusMessage = value;
                OnPropertyChanged();
            }
        }

        public void InitializeSettings()
        {
            SelectedLanguage = string.IsNullOrWhiteSpace(Settings.Default.SelectedLanguage) ? "\uD55C\uAD6D\uC5B4" : Settings.Default.SelectedLanguage;
            RadarProcessorSignalIp = string.IsNullOrWhiteSpace(Settings.Default.RadarProcessorSignalIp) ? "192.168.1.243" : Settings.Default.RadarProcessorSignalIp;
            RadarReceiverIp = string.IsNullOrWhiteSpace(Settings.Default.RadarReceiverIp) ? "0.0.0.0" : Settings.Default.RadarReceiverIp;
            RadarReceiverPort = string.IsNullOrWhiteSpace(Settings.Default.RadarReceiverPort) ? "7777" : Settings.Default.RadarReceiverPort;
            ProcessorReceiverPort = string.IsNullOrWhiteSpace(Settings.Default.ProcessorReceiverPort) ? "9999" : Settings.Default.ProcessorReceiverPort;
            SignalGeneratorControlPort = string.IsNullOrWhiteSpace(Settings.Default.SignalGeneratorControlPort) ? "5555" : Settings.Default.SignalGeneratorControlPort;
            KalmanMeasurementNoiseText = FormatSettingDouble(Settings.Default.KalmanMeasurementNoise, 8.0);
            KalmanProcessNoisePositionText = FormatSettingDouble(Settings.Default.KalmanProcessNoisePosition, 4.0);
            KalmanProcessNoiseVelocityText = FormatSettingDouble(Settings.Default.KalmanProcessNoiseVelocity, 20.0);
            KalmanPredictionHoldSecondsText = FormatSettingDouble(Settings.Default.KalmanPredictionHoldSeconds, 1.0);
            ApplyKalmanSettingsToRuntime();
            SettingsStatusMessage = GetSettingsHintMessage();
        }

        public void InitializeSettingsCommands()
        {
            OpenSettingsCommand = new RelayCommand(_ => IsSettingsOpen = true);
            CloseSettingsCommand = new RelayCommand(_ => IsSettingsOpen = false);
            SaveSettingsCommand = new RelayCommand(_ => SaveSettings());
        }

        private void SaveSettings()
        {
            if (!TryApplyCommunicationSettings(out string statusMessage))
            {
                SettingsStatusMessage = statusMessage;
                return;
            }

            if (!TryApplyKalmanSettings(out statusMessage))
            {
                SettingsStatusMessage = statusMessage;
                return;
            }

            PersistSettings();

            SettingsStatusMessage = string.Format(
                IsEnglish
                    ? "Saved: {0:yyyy-MM-dd HH:mm:ss} / Language {1} / Radar {2} / Processor Listen {3} / Signal Generator {4} / Kalman tuned"
                    : "\uC800\uC7A5 \uC644\uB8CC: {0:yyyy-MM-dd HH:mm:ss} / \uC5B8\uC5B4 {1} / \uB808\uC774\uB354 {2} / \uCC98\uB9AC\uAE30 \uC218\uC2E0 {3} / \uC2E0\uD638\uAE30 \uC81C\uC5B4 {4} / \uCE7C\uB9CC \uD30C\uB77C\uBBF8\uD130 \uC801\uC6A9",
                DateTime.Now,
                SelectedLanguage,
                RadarProcessorSignalIp,
                ProcessorReceiverPort,
                SignalGeneratorControlPort);

            IsSettingsOpen = false;
        }

        private bool TryApplyCommunicationSettings(out string statusMessage)
        {
            if (!TryValidateBindIp(RadarReceiverIp, out statusMessage))
                return false;

            if (!TryParsePort(RadarReceiverPort, out int radarReceiverPort))
            {
                statusMessage = IsEnglish
                    ? "Radar receiver port is invalid."
                    : "\uB808\uC774\uB354 \uC218\uC2E0 Port \uAC12\uC774 \uC62C\uBC14\uB974\uC9C0 \uC54A\uC2B5\uB2C8\uB2E4.";
                return false;
            }

            if (!TryParsePort(ProcessorReceiverPort, out int processorReceiverPort))
            {
                statusMessage = IsEnglish
                    ? "Processor listen port is invalid."
                    : "\uCC98\uB9AC\uAE30 \uC218\uC2E0 Port \uAC12\uC774 \uC62C\uBC14\uB974\uC9C0 \uC54A\uC2B5\uB2C8\uB2E4.";
                return false;
            }

            if (!TryParsePort(SignalGeneratorControlPort, out int signalGeneratorControlPort))
            {
                statusMessage = IsEnglish
                    ? "Signal generator port is invalid."
                    : "\uC2E0\uD638\uAE30 \uC81C\uC5B4 Port \uAC12\uC774 \uC62C\uBC14\uB974\uC9C0 \uC54A\uC2B5\uB2C8\uB2E4.";
                return false;
            }

            RadarReceiverPort = radarReceiverPort.ToString(CultureInfo.InvariantCulture);
            ProcessorReceiverPort = processorReceiverPort.ToString(CultureInfo.InvariantCulture);
            SignalGeneratorControlPort = signalGeneratorControlPort.ToString(CultureInfo.InvariantCulture);

            try
            {
                ReconfigureCommunicationServices();
                statusMessage = null;
                return true;
            }
            catch (Exception ex)
            {
                StopCommunicationServices();
                statusMessage = IsEnglish
                    ? $"Failed to bind receive endpoints. Use 0.0.0.0 or a local adapter IP. ({ex.Message})"
                    : $"수신 바인드에 실패했습니다. 0.0.0.0 또는 이 PC의 로컬 어댑터 IP를 사용하세요. ({ex.Message})";
                return false;
            }
        }

        private bool TryApplyKalmanSettings(out string statusMessage)
        {
            if (!TryParsePositiveDouble(KalmanMeasurementNoiseText, out double measurementNoise))
            {
                statusMessage = IsEnglish
                    ? "Kalman measurement noise is invalid."
                    : "\uCE7C\uB9CC Measurement Noise \uAC12\uC774 \uC62C\uBC14\uB974\uC9C0 \uC54A\uC2B5\uB2C8\uB2E4.";
                return false;
            }

            if (!TryParsePositiveDouble(KalmanProcessNoisePositionText, out double processNoisePosition))
            {
                statusMessage = IsEnglish
                    ? "Kalman process noise position is invalid."
                    : "\uCE7C\uB9CC Process Noise Position \uAC12\uC774 \uC62C\uBC14\uB974\uC9C0 \uC54A\uC2B5\uB2C8\uB2E4.";
                return false;
            }

            if (!TryParsePositiveDouble(KalmanProcessNoiseVelocityText, out double processNoiseVelocity))
            {
                statusMessage = IsEnglish
                    ? "Kalman process noise velocity is invalid."
                    : "\uCE7C\uB9CC Process Noise Velocity \uAC12\uC774 \uC62C\uBC14\uB974\uC9C0 \uC54A\uC2B5\uB2C8\uB2E4.";
                return false;
            }

            if (!TryParsePositiveDouble(KalmanPredictionHoldSecondsText, out double predictionHoldSeconds)
                || predictionHoldSeconds < 0.05
                || predictionHoldSeconds > 10.0)
            {
                statusMessage = IsEnglish
                    ? "Kalman prediction hold seconds must be between 0.05 and 10.0."
                    : "\uCE7C\uB9CC Prediction Hold \uC2DC\uAC04\uC740 0.05~10.0 \uCD08 \uBC94\uC704\uC5EC\uC57C \uD569\uB2C8\uB2E4.";
                return false;
            }

            _kalmanFilterOptions.MeasurementNoise = measurementNoise;
            _kalmanFilterOptions.ProcessNoisePosition = processNoisePosition;
            _kalmanFilterOptions.ProcessNoiseVelocity = processNoiseVelocity;
            _trackPredictionHoldDuration = TimeSpan.FromSeconds(predictionHoldSeconds);
            _kalmanTrackFilterService.UpdateOptions(_kalmanFilterOptions);
            _kalmanTrackFilterService.ResetAll();

            KalmanMeasurementNoiseText = measurementNoise.ToString("0.###", CultureInfo.InvariantCulture);
            KalmanProcessNoisePositionText = processNoisePosition.ToString("0.###", CultureInfo.InvariantCulture);
            KalmanProcessNoiseVelocityText = processNoiseVelocity.ToString("0.###", CultureInfo.InvariantCulture);
            KalmanPredictionHoldSecondsText = predictionHoldSeconds.ToString("0.###", CultureInfo.InvariantCulture);

            statusMessage = null;
            return true;
        }

        private void PersistSettings()
        {
            Settings.Default.SelectedLanguage = SelectedLanguage;
            Settings.Default.RadarProcessorSignalIp = RadarProcessorSignalIp;
            Settings.Default.RadarReceiverIp = RadarReceiverIp;
            Settings.Default.RadarReceiverPort = RadarReceiverPort;
            Settings.Default.ProcessorReceiverPort = ProcessorReceiverPort;
            Settings.Default.SignalGeneratorControlPort = SignalGeneratorControlPort;
            Settings.Default.KalmanMeasurementNoise = _kalmanFilterOptions.MeasurementNoise;
            Settings.Default.KalmanProcessNoisePosition = _kalmanFilterOptions.ProcessNoisePosition;
            Settings.Default.KalmanProcessNoiseVelocity = _kalmanFilterOptions.ProcessNoiseVelocity;
            Settings.Default.KalmanPredictionHoldSeconds = _trackPredictionHoldDuration.TotalSeconds;
            Settings.Default.Save();
        }

        private static bool TryParsePort(string text, out int port)
        {
            if (int.TryParse(text, NumberStyles.Integer, CultureInfo.InvariantCulture, out port))
                return port > 0 && port <= 65535;

            port = 0;
            return false;
        }

        private static bool TryParsePositiveDouble(string text, out double value)
        {
            bool parsed = double.TryParse(text, NumberStyles.Float | NumberStyles.AllowThousands, CultureInfo.InvariantCulture, out value)
                || double.TryParse(text, NumberStyles.Float | NumberStyles.AllowThousands, CultureInfo.CurrentCulture, out value);
            return parsed && value > 0.0;
        }

        private bool TryValidateBindIp(string bindIpText, out string statusMessage)
        {
            statusMessage = null;

            if (string.IsNullOrWhiteSpace(bindIpText)
                || string.Equals(bindIpText.Trim(), "0.0.0.0", StringComparison.OrdinalIgnoreCase)
                || string.Equals(bindIpText.Trim(), "::", StringComparison.OrdinalIgnoreCase))
            {
                return true;
            }

            if (!IPAddress.TryParse(bindIpText.Trim(), out IPAddress bindAddress))
            {
                statusMessage = IsEnglish
                    ? "Receive bind IP is invalid."
                    : "수신 바인드 IP 형식이 올바르지 않습니다.";
                return false;
            }

            if (IPAddress.IsLoopback(bindAddress))
                return true;

            IPAddress[] localAddresses = Dns.GetHostAddresses(Dns.GetHostName());
            bool isLocalAddress = localAddresses.Any(address => Equals(address, bindAddress));
            if (isLocalAddress)
                return true;

            statusMessage = IsEnglish
                ? "Receive bind IP must be 0.0.0.0 or an IP assigned to this PC."
                : "수신 바인드 IP는 0.0.0.0 또는 이 PC에 할당된 IP여야 합니다.";
            return false;
        }

        private void ReconfigureCommunicationServices()
        {
            StopCommunicationServices();

            _udpSignalMonitorService = new UdpSignalMonitorService(RadarReceiverIp, ParsePortOrDefault(RadarReceiverPort, 7777));
            _tcpGraphMonitorService = new TcpGraphMonitorService(_dwellGraphFileStoreService, RadarReceiverIp, ParsePortOrDefault(ProcessorReceiverPort, 9999));
            _controlCommandService = new ControlCommandService(RadarProcessorSignalIp, ParsePortOrDefault(SignalGeneratorControlPort, 5555));

            _udpSignalMonitorService.FrameReceived += SignalService_FrameGenerated;
            _tcpGraphMonitorService.GraphsSaved += TcpGraphMonitorService_GraphsSaved;

            _udpSignalMonitorService.Start();
            _tcpGraphMonitorService.Start();
            _lastDataReceivedUtc = DateTime.MinValue;
            IsCommunicationOnline = false;
        }

        private void StopCommunicationServices()
        {
            if (_udpSignalMonitorService != null)
            {
                _udpSignalMonitorService.FrameReceived -= SignalService_FrameGenerated;
                _udpSignalMonitorService.Dispose();
                _udpSignalMonitorService = null;
            }

            if (_tcpGraphMonitorService != null)
            {
                _tcpGraphMonitorService.GraphsSaved -= TcpGraphMonitorService_GraphsSaved;
                _tcpGraphMonitorService.Dispose();
                _tcpGraphMonitorService = null;
            }
        }

        private static int ParsePortOrDefault(string text, int defaultPort)
        {
            return TryParsePort(text, out int port) ? port : defaultPort;
        }

        private string GetSettingsHintMessage()
        {
            return IsEnglish
                ? "Saved settings stay on screen. Communication is reapplied and Kalman tuning is updated when you save."
                : "\uC124\uC815\uAC12\uC744 \uC800\uC7A5\uD558\uBA74 \uD654\uBA74\uC5D0 \uC720\uC9C0\uB429\uB2C8\uB2E4. \uD1B5\uC2E0 \uC11C\uBE44\uC2A4\uB294 \uC800\uC7A5 \uC2DC \uC7AC\uC801\uC6A9\uB418\uACE0 \uCE7C\uB9CC \uD29C\uB2DD\uB3C4 \uBC14\uB85C \uBC18\uC601\uB429\uB2C8\uB2E4.";
        }

        private void ApplyKalmanSettingsToRuntime()
        {
            TryApplyKalmanSettings(out _);
        }

        private static string FormatSettingDouble(double value, double fallback)
        {
            double normalized = value > 0.0 ? value : fallback;
            return normalized.ToString("0.###", CultureInfo.InvariantCulture);
        }

        private bool IsEnglish => string.Equals(SelectedLanguage, "English", StringComparison.OrdinalIgnoreCase);

        public string AppHeaderCaption => IsEnglish ? "TACTICAL RADAR OBSERVER" : "\uC804\uC220 \uB808\uC774\uB354 \uAD00\uCE21";
        public string AppHeaderTitle => IsEnglish ? "Radar Operation / Analysis" : "\uB808\uC774\uB2E4 \uC6B4\uC6A9/\uBD84\uC11D \uBAA8\uB4DC";
        public string OperationModeButtonText => IsEnglish ? "Operation" : "\uC6B4\uC6A9 \uBAA8\uB4DC";
        public string AnalysisModeButtonText => IsEnglish ? "Analysis" : "\uBD84\uC11D \uBAA8\uB4DC";
        public string TestStartButtonText => IsEnglish ? "Test Start" : "\uC2DC\uD5D8 \uC2DC\uC791";
        public string TrackCountLabelText => IsEnglish ? "TRACKS" : "\uD45C\uC801 \uC218";
        public string ModeLabelText => IsEnglish ? "MODE" : "\uBAA8\uB4DC";
        public string StatusLabelText => IsEnglish ? "STATUS" : "\uC0C1\uD0DC";
        public string SettingsToolTipText => IsEnglish ? "Settings" : "\uC124\uC815";

        public string SettingsCaptionText => IsEnglish ? "SETTINGS" : "\uC2DC\uC2A4\uD15C \uC124\uC815";
        public string SettingsTitleText => IsEnglish ? "Language and Communication" : "\uC5B8\uC5B4 \uBC0F \uD1B5\uC2E0 \uC124\uC815";
        public string SettingsDescriptionText => IsEnglish ? "Manage language, receive endpoints, and test-start command targets." : "\uC5B8\uC5B4, \uC218\uC2E0 \uC885\uB2E8\uC810, \uC2DC\uD5D8 \uC2DC\uC791 \uBA85\uB839 \uC804\uC1A1 \uB300\uC0C1\uC744 \uAD00\uB9AC\uD569\uB2C8\uB2E4.";
        public string SettingsGeneralText => IsEnglish ? "GENERAL" : "\uAE30\uBCF8 \uD658\uACBD";
        public string SettingsLanguageLabelText => IsEnglish ? "Language" : "\uC5B8\uC5B4";
        public string SettingsEndpointsText => IsEnglish ? "ENDPOINTS" : "\uD1B5\uC2E0 \uB300\uC0C1";
        public string SettingsKalmanText => IsEnglish ? "KALMAN FILTER" : "\uCE7C\uB9CC \uD544\uD130";
        public string KalmanMeasurementNoiseLabelText => IsEnglish ? "Measurement Noise" : "Measurement Noise";
        public string KalmanProcessNoisePositionLabelText => IsEnglish ? "Process Noise Position" : "Process Noise Position";
        public string KalmanProcessNoiseVelocityLabelText => IsEnglish ? "Process Noise Velocity" : "Process Noise Velocity";
        public string KalmanPredictionHoldSecondsLabelText => IsEnglish ? "Prediction Hold (sec)" : "Prediction Hold (\uCD08)";
        public string RadarProcessorSignalIpLabelText => IsEnglish ? "Test Start Target IP" : "\uC2DC\uD5D8 \uC2DC\uC791 \uC804\uC1A1 \uB300\uC0C1 IP";
        public string RadarReceiverIpLabelText => IsEnglish ? "Receive Bind IP" : "\uC218\uC2E0 \uBC14\uC778\uB4DC IP";
        public string RadarReceiverPortLabelText => IsEnglish ? "UDP Signal Receive Port" : "UDP \uC2E0\uD638 \uC218\uC2E0 Port";
        public string ProcessorListenPortLabelText => IsEnglish ? "TCP Graph Receive Port" : "TCP \uADF8\uB798\uD504 \uC218\uC2E0 Port";
        public string SignalGeneratorPortLabelText => IsEnglish ? "Test Start Send Port" : "\uC2DC\uD5D8 \uC2DC\uC791 \uC804\uC1A1 Port";
        public string SettingsStatusSectionText => IsEnglish ? "STATUS" : "\uC548\uB0B4";
        public string SettingsCloseText => IsEnglish ? "Close" : "\uB2EB\uAE30";
        public string SettingsSaveText => IsEnglish ? "Save" : "\uC800\uC7A5";
        public string AnalysisSelectedDwellCaptionText => IsEnglish ? "SELECTED DWELL TIME" : "\uC120\uD0DD \uB4DC\uC6F0 \uC2DC\uAC04";
        public string AnalysisSelectedDwellTitleText => IsEnglish ? "Selected Dwell Processing Time" : "\uC120\uD0DD \uB4DC\uC6F0 \uCC98\uB9AC \uC2DC\uAC04";
        public string DwellListCaptionText => IsEnglish ? "DWELL LIST" : "\uB4DC\uC6F0 \uBAA9\uB85D";
        public string RecordedDwellListTitleText => IsEnglish ? "Recorded Dwell List" : "기록된 Dwell 목록";
        public string DwellRangeFilterLabelText => IsEnglish ? "DWELL RANGE FILTER" : "\uB4DC\uC6F0 \uBC94\uC704 \uD544\uD130";
        public string DwellChannelFilterLabelText => IsEnglish ? "CHANNEL FILTER" : "\uCC44\uB110 \uD544\uD130";
        public string DwellStartLabelText => IsEnglish ? "DWELL START" : "\uC2DC\uC791 DWELL";
        public string DwellEndLabelText => IsEnglish ? "DWELL END" : "\uC885\uB8CC DWELL";
        public string DwellChannelInlineLabelText => IsEnglish ? "CHANNEL" : "\uCC44\uB110";
        public string DwellTargetIdFilterLabelText => IsEnglish ? "TGT ID NUMBER" : "TGT ID \uBC88\uD638";
        public string AllChannelsFilterOptionText => IsEnglish ? "ALL CHANNELS" : "\uC804\uCCB4 \uCC44\uB110";
        public string RefreshButtonText => IsEnglish ? "Refresh" : "\uC0C8\uB85C\uACE0\uCE68";
        public string ResetButtonText => IsEnglish ? "Reset" : "\uCD08\uAE30\uD654";
        public string SignalProcessingResultLabelText => IsEnglish ? "SIGNAL PROCESSING RESULT" : "\uC2E0\uD638 \uCC98\uB9AC \uACB0\uACFC";
        public string DetectionMaskLabelText => IsEnglish ? "DETECTION MASK" : "\uD0D0\uC9C0 \uB9C8\uC2A4\uD06C";
        public string MapSectorCaptionText => IsEnglish ? "SECTOR VIEW" : "\uC139\uD130 \uD45C\uC2DC";
        public string MapSectorTitleText => IsEnglish ? "Analysis Track Map" : "\uBD84\uC11D \uD56D\uC801 \uC9C0\uB3C4";
        public string OperationControlTitleText => IsEnglish ? "Operation Control" : "\uC6B4\uC6A9 \uC81C\uC5B4";
        public string OperationMapCaptionText => IsEnglish ? "OPERATION RADAR PLOT" : "\uC6B4\uC6A9 \uB808\uC774\uB354 \uD50C\uB86F";
        public string OperationMapTitleText => IsEnglish ? "Real-Time Detection View" : "\uC2E4\uC2DC\uAC04 \uD0D0\uC9C0 \uD654\uBA74";
        public string ProcessingTimeCaptionText => IsEnglish ? "SIGNAL INTERVAL" : "\uC2E0\uD638 \uC218\uC2E0 \uAC04\uACA9";
        public string RecentTotalProcessingTimeTitleText => IsEnglish ? "Signal Reception Interval" : "\uC2E0\uD638 \uC218\uC2E0 \uAC04\uACA9";
        public string ProcessingYAxisText => IsEnglish ? "Y: Signal Reception Interval" : "Y: \uC2E0\uD638 \uC218\uC2E0 \uAC04\uACA9";
        public string ProcessingXAxisText => IsEnglish ? "X: Dwell ID" : "X: \uB4DC\uC6F0 ID";
        public string AverageProcessingTimeLabelText => IsEnglish ? "AVERAGE SIGNAL INTERVAL" : "\uD3C9\uADE0 \uC2E0\uD638 \uC218\uC2E0 \uAC04\uACA9";
        public string RadarSnapshotCaptionText => IsEnglish ? "SYSTEM STATUS" : "\uC2DC\uC2A4\uD15C \uC0C1\uD0DC";
        public string RadarSnapshotTitleText => IsEnglish ? "System Status" : "\uC2DC\uC2A4\uD15C \uC0C1\uD0DC";
        public string RadarAntennaLabelText => IsEnglish ? "Antenna" : "\uC548\uD14C\uB098";
        public string RadarAntennaValueText => "PESA";
        public string RadarChannelCountLabelText => IsEnglish ? "Channel Count" : "\uCC44\uB110\uC218";
        public string RadarChannelCountValueText => IsEnglish ? "7 ch" : "7\uCC44\uB110";
        public string RadarDetectionRangeLabelText => IsEnglish ? "Detection Range" : "\uD0D0\uC9C0\uBC94\uC704";
        public string RadarDetectionRangeValueText => IsEnglish ? "-40° to +40°" : "-40° ~ +40°";
        public string RadarMaxDistanceLabelText => IsEnglish ? "Max Detection Range" : "\uCD5C\uB300 \uD0D0\uC9C0\uAC70\uB9AC";
        public string RadarMaxDistanceValueText => "5 km";
        public string RadarElevationLabelText => IsEnglish ? "Elevation" : "\uACE0\uAC01";
        public string RadarElevationValueText => "0°";
        public string RadarFrequencyBandLabelText => IsEnglish ? "Frequency Band" : "\uC8FC\uD30C\uC218 \uB300\uC5ED";
        public string RadarFrequencyBandValueText => IsEnglish ? "X-Band" : "X-\uBC34\uB4DC";
        public string RadarFrequencyLabelText => IsEnglish ? "Frequency" : "\uC8FC\uD30C\uC218";
        public string RadarFrequencyValueText => "10 GHz";
        public string RadarPrfLabelText => "PRF";
        public string RadarPrfValueText => "10,000 Hz";
        public string RadarPriLabelText => "PRI";
        public string RadarPriValueText => "100 us";
        public string RadarPulseWidthLabelText => IsEnglish ? "Pulse Width" : "\uD384\uC2A4\uD3ED";
        public string RadarPulseWidthValueText => "1.00 us";
        public string RadarCfarLabelText => "CFAR";
        public string RadarCfarValueText => "CA-CFAR";
        public string RadarKalmanLabelText => IsEnglish ? "Kalman Filter" : "\uCE7C\uB9CC\uD544\uD130";
        public string RadarKalmanValueText => "KF";
        public string TrackDisplayLabelText => IsEnglish ? "Track Trail" : "\uD56D\uC801 \uD45C\uC2DC";
        public string DwellShortLabelText => IsEnglish ? "DWELL" : "\uB4DC\uC6F0";
        public string TracksShortLabelText => IsEnglish ? "TRACKS" : "\uD45C\uC801";
        public string RadarStatusXAxisText => IsEnglish ? "X : Slow Time" : "X : \uC2AC\uB85C \uD0C0\uC784";
        public string RadarStatusYAxisText => IsEnglish ? "Y : Fast Time" : "Y : \uD328\uC2A4\uD2B8 \uD0C0\uC784";
        public string TargetDetailCaptionText => IsEnglish ? "TRACK DETAIL" : "\uD45C\uC801 \uC0C1\uC138";
        public string TargetDetailTitleText => IsEnglish ? "Selected Track Information" : "\uC120\uD0DD \uD45C\uC801 \uC815\uBCF4";
        public string ClassLabelText => IsEnglish ? "CLASS" : "\uBD84\uB958";
        public string VelocityLabelText => IsEnglish ? "VELOCITY" : "\uC18D\uB3C4";
        public string HeadingLabelText => IsEnglish ? "HEADING" : "\uBC29\uD5A5";
        public string AngleLabelText => IsEnglish ? "ANGLE" : "\uAC01\uB3C4";
        public string DistanceLabelText => IsEnglish ? "DISTANCE" : "\uAC70\uB9AC";
        public string TrackStatusLabelText => IsEnglish ? "STATUS" : "\uC0C1\uD0DC";
        public string TrackingStatusValueText => IsEnglish ? "Tracking" : "\uCD94\uC801 \uC911";
        public string NoSelectedTrackText => IsEnglish ? "No track selected" : "\uC120\uD0DD\uB41C \uD45C\uC801 \uC5C6\uC74C";
        public string TargetListCaptionText => IsEnglish ? "TRACK LIST" : "\uD45C\uC801 \uBAA9\uB85D";
        public string DetectedTargetListTitleText => IsEnglish ? "Detected Track List" : "\uD0D0\uC9C0\uB41C \uD45C\uC801 \uB9AC\uC2A4\uD2B8";
        public string DetectedTrackLabelText => IsEnglish ? "Detected Target" : "\uD0D0\uC9C0 \uD45C\uC801";

        private void RaiseLocalizationChanged()
        {
            OnPropertyChanged(nameof(AppHeaderCaption));
            OnPropertyChanged(nameof(AppHeaderTitle));
            OnPropertyChanged(nameof(AppHeaderModeTitle));
            OnPropertyChanged(nameof(AppHeaderModeSubtitle));
            OnPropertyChanged(nameof(OperationModeButtonText));
            OnPropertyChanged(nameof(AnalysisModeButtonText));
            OnPropertyChanged(nameof(TestStartButtonText));
            OnPropertyChanged(nameof(TrackCountLabelText));
            OnPropertyChanged(nameof(ModeLabelText));
            OnPropertyChanged(nameof(StatusLabelText));
            OnPropertyChanged(nameof(SettingsToolTipText));
            OnPropertyChanged(nameof(SettingsCaptionText));
            OnPropertyChanged(nameof(SettingsTitleText));
            OnPropertyChanged(nameof(SettingsDescriptionText));
            OnPropertyChanged(nameof(SettingsGeneralText));
            OnPropertyChanged(nameof(SettingsLanguageLabelText));
            OnPropertyChanged(nameof(SettingsEndpointsText));
            OnPropertyChanged(nameof(SettingsKalmanText));
            OnPropertyChanged(nameof(KalmanMeasurementNoiseLabelText));
            OnPropertyChanged(nameof(KalmanProcessNoisePositionLabelText));
            OnPropertyChanged(nameof(KalmanProcessNoiseVelocityLabelText));
            OnPropertyChanged(nameof(KalmanPredictionHoldSecondsLabelText));
            OnPropertyChanged(nameof(RadarProcessorSignalIpLabelText));
            OnPropertyChanged(nameof(RadarReceiverIpLabelText));
            OnPropertyChanged(nameof(RadarReceiverPortLabelText));
            OnPropertyChanged(nameof(ProcessorListenPortLabelText));
            OnPropertyChanged(nameof(SignalGeneratorPortLabelText));
            OnPropertyChanged(nameof(SettingsStatusSectionText));
            OnPropertyChanged(nameof(SettingsCloseText));
            OnPropertyChanged(nameof(SettingsSaveText));
            OnPropertyChanged(nameof(AnalysisSelectedDwellCaptionText));
            OnPropertyChanged(nameof(AnalysisSelectedDwellTitleText));
            OnPropertyChanged(nameof(DwellListCaptionText));
            OnPropertyChanged(nameof(RecordedDwellListTitleText));
            OnPropertyChanged(nameof(DwellRangeFilterLabelText));
            OnPropertyChanged(nameof(DwellChannelFilterLabelText));
            OnPropertyChanged(nameof(DwellStartLabelText));
            OnPropertyChanged(nameof(DwellEndLabelText));
            OnPropertyChanged(nameof(DwellChannelInlineLabelText));
            OnPropertyChanged(nameof(DwellTargetIdFilterLabelText));
            OnPropertyChanged(nameof(AllChannelsFilterOptionText));
            OnPropertyChanged(nameof(RefreshButtonText));
            OnPropertyChanged(nameof(ResetButtonText));
            OnPropertyChanged(nameof(SignalProcessingResultLabelText));
            OnPropertyChanged(nameof(DetectionMaskLabelText));
            OnPropertyChanged(nameof(MapSectorCaptionText));
            OnPropertyChanged(nameof(MapSectorTitleText));
            OnPropertyChanged(nameof(OperationControlTitleText));
            OnPropertyChanged(nameof(OperationMapCaptionText));
            OnPropertyChanged(nameof(OperationMapTitleText));
            OnPropertyChanged(nameof(ProcessingTimeCaptionText));
            OnPropertyChanged(nameof(RecentTotalProcessingTimeTitleText));
            OnPropertyChanged(nameof(ProcessingYAxisText));
            OnPropertyChanged(nameof(ProcessingXAxisText));
            OnPropertyChanged(nameof(AverageProcessingTimeLabelText));
            OnPropertyChanged(nameof(RadarSnapshotCaptionText));
            OnPropertyChanged(nameof(RadarSnapshotTitleText));
            OnPropertyChanged(nameof(RadarAntennaLabelText));
            OnPropertyChanged(nameof(RadarAntennaValueText));
            OnPropertyChanged(nameof(RadarChannelCountLabelText));
            OnPropertyChanged(nameof(RadarChannelCountValueText));
            OnPropertyChanged(nameof(RadarDetectionRangeLabelText));
            OnPropertyChanged(nameof(RadarDetectionRangeValueText));
            OnPropertyChanged(nameof(RadarMaxDistanceLabelText));
            OnPropertyChanged(nameof(RadarMaxDistanceValueText));
            OnPropertyChanged(nameof(RadarElevationLabelText));
            OnPropertyChanged(nameof(RadarElevationValueText));
            OnPropertyChanged(nameof(RadarFrequencyBandLabelText));
            OnPropertyChanged(nameof(RadarFrequencyBandValueText));
            OnPropertyChanged(nameof(RadarFrequencyLabelText));
            OnPropertyChanged(nameof(RadarFrequencyValueText));
            OnPropertyChanged(nameof(RadarPrfLabelText));
            OnPropertyChanged(nameof(RadarPrfValueText));
            OnPropertyChanged(nameof(RadarPriLabelText));
            OnPropertyChanged(nameof(RadarPriValueText));
            OnPropertyChanged(nameof(RadarPulseWidthLabelText));
            OnPropertyChanged(nameof(RadarPulseWidthValueText));
            OnPropertyChanged(nameof(RadarCfarLabelText));
            OnPropertyChanged(nameof(RadarCfarValueText));
            OnPropertyChanged(nameof(RadarKalmanLabelText));
            OnPropertyChanged(nameof(RadarKalmanValueText));
            OnPropertyChanged(nameof(TrackDisplayLabelText));
            OnPropertyChanged(nameof(DwellShortLabelText));
            OnPropertyChanged(nameof(TracksShortLabelText));
            OnPropertyChanged(nameof(RadarStatusXAxisText));
            OnPropertyChanged(nameof(RadarStatusYAxisText));
            OnPropertyChanged(nameof(TargetDetailCaptionText));
            OnPropertyChanged(nameof(TargetDetailTitleText));
            OnPropertyChanged(nameof(ClassLabelText));
            OnPropertyChanged(nameof(VelocityLabelText));
            OnPropertyChanged(nameof(HeadingLabelText));
            OnPropertyChanged(nameof(AngleLabelText));
            OnPropertyChanged(nameof(DistanceLabelText));
            OnPropertyChanged(nameof(TrackStatusLabelText));
            OnPropertyChanged(nameof(TrackingStatusValueText));
            OnPropertyChanged(nameof(NoSelectedTrackText));
            OnPropertyChanged(nameof(TargetListCaptionText));
            OnPropertyChanged(nameof(DetectedTargetListTitleText));
            OnPropertyChanged(nameof(DetectedTrackLabelText));
            OnPropertyChanged(nameof(KalmanFilterButtonText));
            OnPropertyChanged(nameof(CommunicationStatusText));
            OnPropertyChanged(nameof(CurrentModeLabel));
            OnPropertyChanged(nameof(CurrentModeDescription));
            OnPropertyChanged(nameof(SelectedTrackNameDisplay));
        }

    }
}
