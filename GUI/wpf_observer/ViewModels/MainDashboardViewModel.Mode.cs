using System;

namespace wpf_observer.ViewModels
{
    public partial class MainDashboardViewModel
    {
        public bool IsKalmanFilterEnabled
        {
            get => _isKalmanFilterEnabled;
            set
            {
                if (_isKalmanFilterEnabled == value)
                    return;

                _isKalmanFilterEnabled = value;
                _kalmanTrackFilterService.ResetAll();
                OnPropertyChanged();
                OnPropertyChanged(nameof(KalmanFilterButtonText));
                OnPropertyChanged(nameof(KalmanToggleStateText));
            }
        }

        public string KalmanFilterButtonText => IsEnglish
            ? (IsKalmanFilterEnabled ? "Kalman ON" : "Kalman OFF")
            : (IsKalmanFilterEnabled ? "\uCE7C\uB9CC \uD544\uD130 ON" : "\uCE7C\uB9CC \uD544\uD130 OFF");

        public string KalmanToggleStateText => IsKalmanFilterEnabled ? "ON" : "OFF";

        public bool IsTrackDisplayEnabled
        {
            get => _isTrackDisplayEnabled;
            set
            {
                if (_isTrackDisplayEnabled == value)
                    return;

                _isTrackDisplayEnabled = value;
                OnPropertyChanged();
                OnPropertyChanged(nameof(TrackDisplayToggleStateText));
            }
        }

        public string TrackDisplayToggleStateText => IsTrackDisplayEnabled ? "ON" : "OFF";

        public bool IsCommunicationOnline
        {
            get => _isCommunicationOnline;
            private set
            {
                if (_isCommunicationOnline == value)
                    return;

                _isCommunicationOnline = value;
                OnPropertyChanged();
                OnPropertyChanged(nameof(CommunicationStatusText));
            }
        }

        public string CommunicationStatusText => IsEnglish
            ? (IsCommunicationOnline ? "Receiving Signal" : "Waiting for Signal")
            : (IsCommunicationOnline ? "\uC2E0\uD638 \uC218\uC2E0\uC911" : "\uC2E0\uD638 \uB300\uAE30\uC911");

        public DashboardMode CurrentMode
        {
            get => _currentMode;
            set
            {
                if (_currentMode == value)
                    return;

                _currentMode = value;
                OnPropertyChanged();
                OnPropertyChanged(nameof(IsOperationMode));
                OnPropertyChanged(nameof(IsAnalysisMode));
                OnPropertyChanged(nameof(CurrentModeLabel));
                OnPropertyChanged(nameof(CurrentModeDescription));
                OnPropertyChanged(nameof(AppHeaderModeTitle));
                OnPropertyChanged(nameof(AppHeaderModeSubtitle));
            }
        }

        public bool IsOperationMode => CurrentMode == DashboardMode.Operation;

        public bool IsAnalysisMode => CurrentMode == DashboardMode.Analysis;

        public string CurrentModeLabel => IsEnglish
            ? (IsOperationMode ? "Operation" : "Analysis")
            : (IsOperationMode ? "\uC6B4\uC6A9" : "\uBD84\uC11D");

        public string CurrentModeDescription => IsOperationMode
            ? (IsEnglish ? "Live tactical monitoring and track supervision" : "\uC2E4\uC2DC\uAC04 \uC804\uC220 \uAC10\uC2DC \uBC0F \uD45C\uC801 \uCD94\uC801")
            : (IsEnglish ? "Recorded signal inspection and graph analysis" : "\uAE30\uB85D \uC2E0\uD638 \uC810\uAC80 \uBC0F \uADF8\uB798\uD504 \uBD84\uC11D");

        public string AppHeaderModeTitle => IsOperationMode
            ? (IsEnglish ? "Observer Operation View" : "\uC635\uC800\uBC84 \uC6B4\uC6A9 \uD654\uBA74")
            : (IsEnglish ? "Observer Analysis View" : "\uC635\uC800\uBC84 \uBD84\uC11D \uD654\uBA74");

        public string AppHeaderModeSubtitle => IsOperationMode
            ? (IsEnglish ? "obs-01  |  Live tactical monitoring and track supervision" : "obs-01  |  \uC2E4\uC2DC\uAC04 \uC804\uC220 \uAC10\uC2DC \uBC0F \uD45C\uC801 \uCD94\uC801")
            : (IsEnglish ? "obs-01  |  Recorded signal inspection and graph analysis" : "obs-01  |  \uAE30\uB85D \uC2E0\uD638 \uC810\uAC80 \uBC0F \uADF8\uB798\uD504 \uBD84\uC11D");

        public string CurrentTimeText => DateTime.Now.ToString("HH:mm:ss");

        public string CurrentDateText => DateTime.Now.ToString("yyyy-MM-dd");
    }
}
