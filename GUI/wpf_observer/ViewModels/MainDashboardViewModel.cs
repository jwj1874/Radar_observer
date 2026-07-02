using System;
using System.Collections.Generic;
using System.Collections.ObjectModel;
using System.ComponentModel;
using System.Diagnostics;
using System.Media;
using System.Runtime.CompilerServices;
using System.Threading.Tasks;
using System.Windows.Input;
using System.Windows.Threading;
using wpf_observer.Commands;
using wpf_observer.Models;
using wpf_observer.Services;

namespace wpf_observer.ViewModels
{
    public enum DashboardMode
    {
        Operation,
        Analysis
    }

    public partial class MainDashboardViewModel : INotifyPropertyChanged
    {
        private static readonly TimeSpan DetectionSoundCooldown = TimeSpan.FromMilliseconds(120);

        private UdpSignalMonitorService _udpSignalMonitorService;
        private TcpGraphMonitorService _tcpGraphMonitorService;
        private ControlCommandService _controlCommandService;
        private readonly KalmanTrackFilterService _kalmanTrackFilterService;
        private readonly RadarSignalFrameStoreService _signalFrameStoreService;
        private readonly DwellGraphFileStoreService _dwellGraphFileStoreService;
        private readonly SoundPlayer _detectionSoundPlayer;
        private readonly Dictionary<string, AircraftTrack> _tracksById = new Dictionary<string, AircraftTrack>(StringComparer.Ordinal);
        private readonly Dictionary<string, DateTime> _trackLastMeasurementUtc = new Dictionary<string, DateTime>(StringComparer.Ordinal);
        private readonly Dictionary<string, uint> _trackLastMeasurementDwellId = new Dictionary<string, uint>(StringComparer.Ordinal);
        private readonly KalmanFilterOptions _kalmanFilterOptions = new KalmanFilterOptions();

        private RadarSignalFrame _latestSignalFrame;
        private DateTime _lastDetectionSoundUtc = DateTime.MinValue;
        private DateTime _lastDataReceivedUtc = DateTime.MinValue;
        private double _displayThetaDeg;
        private double _displayPhiDeg;
        private bool _hasDisplayAngles;

        private AircraftTrack _selectedTrack;
        private DashboardMode _currentMode = DashboardMode.Operation;
        private string _selectedAnalysisTrackId;
        private int _analysisGraphRefreshVersion;
        private readonly DispatcherTimer _communicationStatusTimer;
        private readonly DispatcherTimer _trackPredictionTimer;
        private bool _isCommunicationOnline;
        private bool _isKalmanFilterEnabled;
        private bool _isTrackDisplayEnabled = true;
        private TimeSpan _trackPredictionHoldDuration = TimeSpan.FromSeconds(1.0);
        private const uint TrackChannelCycleLength = 7;
        private const uint TrackRetentionMissedChannelVisits = 3;

        public ObservableCollection<AircraftTrack> Tracks { get; }

        public ObservableCollection<AnalysisTrackPath> AnalysisTracks { get; }

        public ObservableCollection<ProcessingTimelinePoint> ProcessingTimelinePoints { get; } = new ObservableCollection<ProcessingTimelinePoint>();

        public ObservableCollection<ProcessingTimelinePoint> ProcessingTotalTimelinePoints { get; } = new ObservableCollection<ProcessingTimelinePoint>();

        public RadarModel OperationRadar { get; }

        public RadarSignalFrameStoreService SignalFrameStoreService { get; }

        public DwellGraphFileStoreService DwellGraphFileStoreService { get; }

        public int AnalysisGraphRefreshVersion
        {
            get => _analysisGraphRefreshVersion;
            private set
            {
                if (_analysisGraphRefreshVersion == value)
                    return;

                _analysisGraphRefreshVersion = value;
                OnPropertyChanged();
            }
        }

        public ICommand SelectTrackCommand { get; }

        public ICommand SelectAnalysisTrackPointCommand { get; }

        public ICommand SwitchToOperationCommand { get; }

        public ICommand SwitchToAnalysisCommand { get; }

        public ICommand SendTestStartCommand { get; }

        public ICommand ToggleKalmanFilterCommand { get; }

        public ICommand ToggleTrackDisplayCommand { get; }

        public ICommand OpenSettingsCommand { get; private set; }

        public ICommand CloseSettingsCommand { get; private set; }

        public ICommand SaveSettingsCommand { get; private set; }

        public MainDashboardViewModel()
        {
            _signalFrameStoreService = new RadarSignalFrameStoreService();
            _dwellGraphFileStoreService = new DwellGraphFileStoreService();
            _kalmanTrackFilterService = new KalmanTrackFilterService(_kalmanFilterOptions);
            OperationRadar = CreateOperationRadar();
            Tracks = new ObservableCollection<AircraftTrack>();
            AnalysisTracks = new ObservableCollection<AnalysisTrackPath>();
            _detectionSoundPlayer = CreateDetectionSoundPlayer();
            SignalFrameStoreService = _signalFrameStoreService;
            DwellGraphFileStoreService = _dwellGraphFileStoreService;
            InitializeSettings();

            if (Tracks.Count > 0)
                SelectedTrack = Tracks[0];

            SelectTrackCommand = new RelayCommand(param =>
            {
                if (param is AircraftTrack track)
                    SelectedTrack = track;
            });
            SelectAnalysisTrackPointCommand = new RelayCommand(param =>
            {
                if (param is AnalysisTrackPoint point)
                    SelectAnalysisTrackPoint(point);
            });

            InitializeAnalysisCommands();
            InitializeSettingsCommands();
            SwitchToOperationCommand = new RelayCommand(_ => CurrentMode = DashboardMode.Operation);
            SwitchToAnalysisCommand = new RelayCommand(_ => CurrentMode = DashboardMode.Analysis);
            SendTestStartCommand = new RelayCommand(_ => _ = SendTestStartAsync());
            ToggleKalmanFilterCommand = new RelayCommand(_ => IsKalmanFilterEnabled = !IsKalmanFilterEnabled);
            ToggleTrackDisplayCommand = new RelayCommand(_ => IsTrackDisplayEnabled = !IsTrackDisplayEnabled);

            _communicationStatusTimer = new DispatcherTimer
            {
                Interval = TimeSpan.FromMilliseconds(250)
            };
            _communicationStatusTimer.Tick += CommunicationStatusTimer_Tick;
            _communicationStatusTimer.Start();

            _trackPredictionTimer = new DispatcherTimer
            {
                Interval = TimeSpan.FromMilliseconds(33)
            };
            _trackPredictionTimer.Tick += TrackPredictionTimer_Tick;
            _trackPredictionTimer.Start();

            ReconfigureCommunicationServices();
        }

        private static RadarModel CreateOperationRadar()
        {
            return new RadarModel
            {
                Name = "Primary Operation Radar",
                CanvasWidth = 900.0,
                CanvasHeight = 900.0,
                PlotCenterX = 450.0,
                PlotCenterY = 780.0,
                PlotRadiusPixels = 380.0,
                MaxDetectionRangeMeters = 4000.0,
                MidDetectionRangeMeters = 3000.0,
                NearDetectionRangeMeters = 2000.0,
                CoreDetectionRangeMeters = 1000.0
            };
        }

        public event PropertyChangedEventHandler PropertyChanged;

        protected void OnPropertyChanged([CallerMemberName] string propertyName = null)
        {
            PropertyChanged?.Invoke(this, new PropertyChangedEventArgs(propertyName));
        }

        private async Task SendTestStartAsync()
        {
            try
            {
                await _controlCommandService.SendTestStartButtonAsync();
            }
            catch (Exception ex)
            {
                Debug.WriteLine($"[MainDashboardViewModel] Failed to send test start command: {ex.Message}");
            }
        }
    }
}
