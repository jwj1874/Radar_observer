using System;
using System.Collections.Generic;
using System.Collections.ObjectModel;
using System.Linq;
using System.Windows;
using System.Windows.Input;
using System.Windows.Media;
using wpf_observer.Commands;
using wpf_observer.Models;
using wpf_observer.Services;

namespace wpf_observer.ViewModels
{
    public partial class MainDashboardViewModel
    {
        private RadarSignalFrame _selectedAnalysisDwell;
        private string _analysisDwellStartText = string.Empty;
        private string _analysisDwellEndText = string.Empty;
        private string _analysisTargetTrackNumberText = string.Empty;
        private string _selectedAnalysisChannelFilter = string.Empty;
        private uint? _selectedAnalysisPointDwellId;
        private string _selectedAnalysisPointTrackId;
        private int? _selectedAnalysisPointChannelId;
        private bool _preserveSelectedAnalysisPointOnDwellChange;

        public ObservableCollection<RadarSignalFrame> FilteredDwellFrames { get; } = new ObservableCollection<RadarSignalFrame>();
        public ObservableCollection<AnalysisTrackPoint> SelectedAnalysisDwellPoints { get; } = new ObservableCollection<AnalysisTrackPoint>();

        public RadarSignalFrame SelectedAnalysisDwell
        {
            get => _selectedAnalysisDwell;
            set
            {
                if (_selectedAnalysisDwell == value)
                    return;

                _selectedAnalysisDwell = value;
                if (!_preserveSelectedAnalysisPointOnDwellChange)
                    ClearSelectedAnalysisPoint();
                OnPropertyChanged();
                RaiseAnalysisSelectionChanged();
            }
        }

        public string AnalysisDwellStartText
        {
            get => _analysisDwellStartText;
            set
            {
                if (_analysisDwellStartText == value)
                    return;

                _analysisDwellStartText = value;
                OnPropertyChanged();
            }
        }

        public string AnalysisDwellEndText
        {
            get => _analysisDwellEndText;
            set
            {
                if (_analysisDwellEndText == value)
                    return;

                _analysisDwellEndText = value;
                OnPropertyChanged();
            }
        }

        public string AnalysisTargetTrackNumberText
        {
            get => _analysisTargetTrackNumberText;
            set
            {
                string normalized = value ?? string.Empty;
                if (_analysisTargetTrackNumberText == normalized)
                    return;

                _analysisTargetTrackNumberText = normalized;
                OnPropertyChanged();
            }
        }

        public string SelectedAnalysisChannelFilter
        {
            get => _selectedAnalysisChannelFilter;
            set
            {
                string normalized = value ?? string.Empty;
                if (_selectedAnalysisChannelFilter == normalized)
                    return;

                _selectedAnalysisChannelFilter = normalized;
                OnPropertyChanged();
            }
        }

        public ICommand ApplyDwellFilterCommand { get; private set; }

        public ICommand ResetAnalysisFilterCommand { get; private set; }

        public uint? SelectedAnalysisGraphDwellId => _selectedAnalysisDwell?.DwellId;

        public string SelectedAnalysisTrackId
        {
            get => _selectedAnalysisTrackId;
            set
            {
                if (_selectedAnalysisTrackId == value)
                    return;

                _selectedAnalysisTrackId = value;
                UpdateAnalysisTrackSelectionState();
                OnPropertyChanged();
            }
        }

        public AnalysisTrackPath SelectedAnalysisTrack =>
            AnalysisTracks.FirstOrDefault(track => track.TrackId == SelectedAnalysisTrackId);

        public double SelectedAnalysisPcTimeMilliseconds => (_selectedAnalysisDwell?.PcTime ?? 0.0) * 1000.0;

        public double SelectedAnalysisMtiTimeMilliseconds => (_selectedAnalysisDwell?.MtiTime ?? 0.0) * 1000.0;

        public double SelectedAnalysisMtdTimeMilliseconds => (_selectedAnalysisDwell?.MtdTime ?? 0.0) * 1000.0;

        public double SelectedAnalysisCfarTimeMilliseconds => (_selectedAnalysisDwell?.CfarTime ?? 0.0) * 1000.0;

        public double SelectedAnalysisClusterTimeMilliseconds => (_selectedAnalysisDwell?.ClusterTime ?? 0.0) * 1000.0;

        public double SelectedAnalysisMaxProcessingTimeMilliseconds
        {
            get
            {
                double max = SelectedAnalysisPcTimeMilliseconds;
                if (SelectedAnalysisMtiTimeMilliseconds > max)
                    max = SelectedAnalysisMtiTimeMilliseconds;
                if (SelectedAnalysisMtdTimeMilliseconds > max)
                    max = SelectedAnalysisMtdTimeMilliseconds;
                if (SelectedAnalysisCfarTimeMilliseconds > max)
                    max = SelectedAnalysisCfarTimeMilliseconds;
                if (SelectedAnalysisClusterTimeMilliseconds > max)
                    max = SelectedAnalysisClusterTimeMilliseconds;
                return max;
            }
        }

        public double SelectedAnalysisPcTimeBarHeight => ToAnalysisProcessingBarHeight(SelectedAnalysisPcTimeMilliseconds);

        public double SelectedAnalysisMtiTimeBarHeight => ToAnalysisProcessingBarHeight(SelectedAnalysisMtiTimeMilliseconds);

        public double SelectedAnalysisMtdTimeBarHeight => ToAnalysisProcessingBarHeight(SelectedAnalysisMtdTimeMilliseconds);

        public double SelectedAnalysisCfarTimeBarHeight => ToAnalysisProcessingBarHeight(SelectedAnalysisCfarTimeMilliseconds);

        public double SelectedAnalysisClusterTimeBarHeight => ToAnalysisProcessingBarHeight(SelectedAnalysisClusterTimeMilliseconds);

        public string SelectedAnalysisResultSummary => _selectedAnalysisDwell == null
            ? "No dwell selected"
            : $"DWELL {_selectedAnalysisDwell.DwellId:000000} / TARGETS {_selectedAnalysisDwell.TargetNum:00}";

        public string SelectedAnalysisAngleSummary => _selectedAnalysisDwell == null
            ? "THETA -- / PHI --"
            : $"THETA {_selectedAnalysisDwell.ThetaDeg:0.0} / PHI {_selectedAnalysisDwell.PhiDeg:0.0}";

        public double SelectedAnalysisTotalProcessingTimeMilliseconds =>
            SelectedAnalysisPcTimeMilliseconds +
            SelectedAnalysisMtiTimeMilliseconds +
            SelectedAnalysisMtdTimeMilliseconds +
            SelectedAnalysisCfarTimeMilliseconds +
            SelectedAnalysisClusterTimeMilliseconds;

        public double SelectedAnalysisTotalTimeBarHeight => ToAnalysisProcessingBarHeight(SelectedAnalysisTotalProcessingTimeMilliseconds);

        public string SelectedAnalysisDetectionResultText
        {
            get
            {
                if (_selectedAnalysisDwell == null)
                    return "No detection result";

                return _selectedAnalysisDwell.TargetNum > 0
                    ? $"Detections confirmed: {_selectedAnalysisDwell.TargetNum:00}"
                    : "No detections in dwell";
            }
        }

        public string SelectedAnalysisRawGraphStatus => GetGraphStatusText(DwellGraphKind.RawSignalPower);

        public string SelectedAnalysisPcGraphStatus => GetGraphStatusText(DwellGraphKind.PulseCompression);

        public string SelectedAnalysisDopplerGraphStatus => GetGraphStatusText(DwellGraphKind.DopplerPowerMap);

        public string SelectedAnalysisCfarGraphStatus => GetGraphStatusText(DwellGraphKind.CfarThresholdMap);

        public string SelectedAnalysisMaskGraphStatus => GetGraphStatusText(DwellGraphKind.DetectionMask);

        private void InitializeAnalysisCommands()
        {
            ApplyDwellFilterCommand = new RelayCommand(_ => RefreshAnalysisDwellList());
            ResetAnalysisFilterCommand = new RelayCommand(_ => ResetAnalysisDwellList());
        }

        private void RefreshAnalysisDwellList()
        {
            uint? start = ParseDwellBoundary(AnalysisDwellStartText);
            uint? end = ParseDwellBoundary(AnalysisDwellEndText);
            int? channelId = ParseAnalysisChannelFilter(SelectedAnalysisChannelFilter);
            int? targetTrackNumber = ParseTargetTrackNumberFilter(AnalysisTargetTrackNumberText);

            if (start.HasValue && end.HasValue && start.Value > end.Value)
            {
                uint swapped = start.Value;
                start = end.Value;
                end = swapped;
            }

            uint? selectedDwellId = SelectedAnalysisDwell?.DwellId;

            var frames = _signalFrameStoreService
                .GetAllFrames()
                .Where(frame => !start.HasValue || frame.DwellId >= start.Value)
                .Where(frame => !end.HasValue || frame.DwellId <= end.Value)
                .Where(frame => !channelId.HasValue || GetAnalysisChannelId(frame) == channelId.Value)
                .Where(frame => FrameMatchesTrackNumberFilter(frame, targetTrackNumber))
                .OrderByDescending(frame => frame.DwellId)
                .ToArray();

            FilteredDwellFrames.Clear();
            foreach (RadarSignalFrame frame in frames)
            {
                FilteredDwellFrames.Add(frame);
            }

            RebuildAnalysisTracks();

            if (selectedDwellId.HasValue)
            {
                foreach (RadarSignalFrame frame in FilteredDwellFrames)
                {
                    if (frame.DwellId == selectedDwellId.Value)
                    {
                        SelectedAnalysisDwell = frame;
                        return;
                    }
                }
            }

            SelectedAnalysisDwell = FilteredDwellFrames.FirstOrDefault();
        }

        private void ResetAnalysisDwellList()
        {
            AnalysisDwellStartText = string.Empty;
            AnalysisDwellEndText = string.Empty;
            AnalysisTargetTrackNumberText = string.Empty;
            SelectedAnalysisChannelFilter = string.Empty;

            ClearSelectedAnalysisPoint();
            SelectedAnalysisTrackId = null;
            SelectedAnalysisDwell = null;

            FilteredDwellFrames.Clear();
            SelectedAnalysisDwellPoints.Clear();
            AnalysisTracks.Clear();
            OnPropertyChanged(nameof(SelectedAnalysisTrack));
        }

        private static uint? ParseDwellBoundary(string text)
        {
            if (string.IsNullOrWhiteSpace(text))
                return null;

            return uint.TryParse(text.Trim(), out uint value) ? value : (uint?)null;
        }

        private static int? ParseAnalysisChannelFilter(string value)
        {
            if (string.IsNullOrWhiteSpace(value))
                return null;

            return int.TryParse(value, out int channelId) ? channelId : (int?)null;
        }

        private static int GetAnalysisChannelId(RadarSignalFrame frame)
        {
            return DwellChannelMapper.GetChannelId(frame?.PhiDeg ?? 0.0);
        }

        private static int? ParseTargetTrackNumberFilter(string text)
        {
            if (string.IsNullOrWhiteSpace(text))
                return null;

            return int.TryParse(text.Trim(), out int trackNumber) && trackNumber > 0
                ? trackNumber
                : (int?)null;
        }

        private static bool FrameMatchesTrackNumberFilter(RadarSignalFrame frame, int? targetTrackNumber)
        {
            if (!targetTrackNumber.HasValue)
                return true;

            if (frame?.Targets == null || frame.Targets.Count == 0)
                return false;

            return frame.Targets.Any(target =>
                target != null
                && !string.IsNullOrWhiteSpace(target.TrackId)
                && TryParseTrackNumber(target.TrackId, out int parsedTrackNumber)
                && parsedTrackNumber == targetTrackNumber.Value);
        }

        private static bool TryParseTrackNumber(string trackId, out int trackNumber)
        {
            trackNumber = 0;
            if (string.IsNullOrWhiteSpace(trackId))
                return false;

            int separatorIndex = trackId.LastIndexOf('-');
            string numericPart = separatorIndex >= 0
                ? trackId.Substring(separatorIndex + 1)
                : trackId;

            return int.TryParse(numericPart, out trackNumber);
        }

        private void RaiseAnalysisSelectionChanged()
        {
            SyncSelectedAnalysisTrackIdFromDwell();
            if (!_preserveSelectedAnalysisPointOnDwellChange)
                SyncSelectedAnalysisPointFromDwell();
            RefreshSelectedAnalysisDwellPoints();
            UpdateAnalysisTrackSelectionState();
            OnPropertyChanged(nameof(SelectedAnalysisResultSummary));
            OnPropertyChanged(nameof(SelectedAnalysisAngleSummary));
            OnPropertyChanged(nameof(SelectedAnalysisPcTimeMilliseconds));
            OnPropertyChanged(nameof(SelectedAnalysisMtiTimeMilliseconds));
            OnPropertyChanged(nameof(SelectedAnalysisMtdTimeMilliseconds));
            OnPropertyChanged(nameof(SelectedAnalysisCfarTimeMilliseconds));
            OnPropertyChanged(nameof(SelectedAnalysisClusterTimeMilliseconds));
            OnPropertyChanged(nameof(SelectedAnalysisMaxProcessingTimeMilliseconds));
            OnPropertyChanged(nameof(SelectedAnalysisTotalProcessingTimeMilliseconds));
            OnPropertyChanged(nameof(SelectedAnalysisDetectionResultText));
            OnPropertyChanged(nameof(SelectedAnalysisPcTimeBarHeight));
            OnPropertyChanged(nameof(SelectedAnalysisMtiTimeBarHeight));
            OnPropertyChanged(nameof(SelectedAnalysisMtdTimeBarHeight));
            OnPropertyChanged(nameof(SelectedAnalysisCfarTimeBarHeight));
            OnPropertyChanged(nameof(SelectedAnalysisClusterTimeBarHeight));
            OnPropertyChanged(nameof(SelectedAnalysisTotalTimeBarHeight));
            OnPropertyChanged(nameof(SelectedAnalysisRawGraphStatus));
            OnPropertyChanged(nameof(SelectedAnalysisPcGraphStatus));
            OnPropertyChanged(nameof(SelectedAnalysisDopplerGraphStatus));
            OnPropertyChanged(nameof(SelectedAnalysisCfarGraphStatus));
            OnPropertyChanged(nameof(SelectedAnalysisMaskGraphStatus));
            OnPropertyChanged(nameof(SelectedAnalysisGraphDwellId));
            OnPropertyChanged(nameof(SelectedAnalysisTrack));
        }

        private double ToAnalysisProcessingBarHeight(double milliseconds)
        {
            const double minHeight = 10.0;
            const double maxHeight = 140.0;

            if (milliseconds <= 0.0)
                return 0.0;

            double peak = Math.Max(SelectedAnalysisMaxProcessingTimeMilliseconds, SelectedAnalysisTotalProcessingTimeMilliseconds);
            if (peak <= 0.0)
                return 0.0;

            double ratio = milliseconds / peak;
            if (ratio > 1.0)
                ratio = 1.0;

            return minHeight + ratio * (maxHeight - minHeight);
        }

        private string GetGraphStatusText(DwellGraphKind kind)
        {
            if (_selectedAnalysisDwell == null)
                return "--";

            return _dwellGraphFileStoreService.GraphFileExists(_selectedAnalysisDwell.DwellId, kind)
                ? "READY"
                : "MISSING";
        }

        private void RebuildAnalysisTracks()
        {
            var trackModels = new List<AnalysisTrackPath>();
            var groupedTargets = FilteredDwellFrames
                .OrderBy(frame => frame.DwellId)
                .SelectMany(frame => frame.Targets.Select(target => new { frame, target }))
                .Where(item => item.target.ChannelId > 0 && !string.IsNullOrWhiteSpace(item.target.TrackId))
                .GroupBy(item => item.target.TrackId)
                .OrderBy(group => group.Key, StringComparer.Ordinal);

            foreach (var trackGroup in groupedTargets)
            {
                var trackModel = new AnalysisTrackPath
                {
                    TrackId = trackGroup.Key,
                    ChannelId = trackGroup.First().target.ChannelId
                };

                var polylinePoints = new PointCollection();
                foreach (var item in trackGroup.OrderBy(entry => entry.frame.DwellId))
                {
                    AnalysisTrackPoint point = CreateAnalysisTrackPoint(item.frame, item.target);
                    trackModel.Points.Add(point);
                    polylinePoints.Add(new Point(point.X, point.Y));
                }

                trackModel.PolylinePoints = polylinePoints;
                trackModels.Add(trackModel);
            }

            AnalysisTracks.Clear();
            foreach (AnalysisTrackPath trackModel in trackModels)
            {
                AnalysisTracks.Add(trackModel);
            }

            if (AnalysisTracks.Count == 0)
            {
                SelectedAnalysisTrackId = null;
                return;
            }

            if (!AnalysisTracks.Any(track => track.TrackId == SelectedAnalysisTrackId))
                SelectedAnalysisTrackId = null;

            bool hasSelectedPoint = AnalysisTracks.Any(track =>
                track.Points.Any(point =>
                    point.DwellId == _selectedAnalysisPointDwellId
                    && point.TrackId == _selectedAnalysisPointTrackId
                    && point.ChannelId == _selectedAnalysisPointChannelId));
            if (!hasSelectedPoint)
                ClearSelectedAnalysisPoint();

            RefreshSelectedAnalysisDwellPoints();
            UpdateAnalysisTrackSelectionState();
            OnPropertyChanged(nameof(SelectedAnalysisTrack));
        }

        private AnalysisTrackPoint CreateAnalysisTrackPoint(RadarSignalFrame frame, RadarSignalTarget target)
        {
            double radius = target.DistanceMeters / OperationRadar.MaxDetectionRangeMeters * OperationRadar.PlotRadiusPixels;
            double phiRad = target.PhiDeg * Math.PI / 180.0;

            return new AnalysisTrackPoint
            {
                DwellId = frame.DwellId,
                ChannelId = target.ChannelId,
                TrackId = target.TrackId,
                DistanceMeters = target.DistanceMeters,
                PhiDeg = target.PhiDeg,
                X = OperationRadar.PlotCenterX + Math.Sin(phiRad) * radius,
                Y = OperationRadar.PlotCenterY - Math.Cos(phiRad) * radius
            };
        }

        private void SelectAnalysisTrackPoint(AnalysisTrackPoint point)
        {
            if (point == null)
                return;

            _selectedAnalysisPointDwellId = point.DwellId;
            _selectedAnalysisPointTrackId = point.TrackId;
            _selectedAnalysisPointChannelId = point.ChannelId;
            SelectedAnalysisTrackId = point.TrackId;

            RadarSignalFrame matchedFrame = FilteredDwellFrames.FirstOrDefault(frame => frame.DwellId == point.DwellId);
            if (matchedFrame != null)
            {
                _preserveSelectedAnalysisPointOnDwellChange = true;
                try
                {
                    SelectedAnalysisDwell = matchedFrame;
                }
                finally
                {
                    _preserveSelectedAnalysisPointOnDwellChange = false;
                }
            }

            UpdateAnalysisTrackSelectionState();
        }

        private void SyncSelectedAnalysisTrackIdFromDwell()
        {
            if (_selectedAnalysisDwell == null)
            {
                SelectedAnalysisTrackId = null;
                return;
            }

            bool hasSelectedTrackInDwell = _selectedAnalysisDwell.Targets.Any(target => target.TrackId == SelectedAnalysisTrackId);
            if (hasSelectedTrackInDwell)
                return;

            RadarSignalTarget firstTarget = _selectedAnalysisDwell.Targets.FirstOrDefault();
            SelectedAnalysisTrackId = firstTarget?.TrackId;
        }

        private void SyncSelectedAnalysisPointFromDwell()
        {
            if (_selectedAnalysisDwell == null)
            {
                ClearSelectedAnalysisPoint();
                return;
            }

            RadarSignalTarget selectedTarget = _selectedAnalysisDwell.Targets
                .FirstOrDefault(target => target.TrackId == SelectedAnalysisTrackId)
                ?? _selectedAnalysisDwell.Targets.FirstOrDefault();

            if (selectedTarget == null)
            {
                ClearSelectedAnalysisPoint();
                return;
            }

            _selectedAnalysisPointDwellId = _selectedAnalysisDwell.DwellId;
            _selectedAnalysisPointTrackId = selectedTarget.TrackId;
            _selectedAnalysisPointChannelId = selectedTarget.ChannelId;
        }

        private void UpdateAnalysisTrackSelectionState()
        {
            foreach (AnalysisTrackPath track in AnalysisTracks)
            {
                bool isTrackSelected = track.TrackId == SelectedAnalysisTrackId;
                track.IsSelected = isTrackSelected;

                foreach (AnalysisTrackPoint point in track.Points)
                {
                    point.IsSelected = point.DwellId == _selectedAnalysisPointDwellId
                        && point.TrackId == _selectedAnalysisPointTrackId
                        && point.ChannelId == _selectedAnalysisPointChannelId;
                }
            }

            foreach (AnalysisTrackPoint point in SelectedAnalysisDwellPoints)
            {
                point.IsSelected = point.DwellId == _selectedAnalysisPointDwellId
                    && point.TrackId == _selectedAnalysisPointTrackId
                    && point.ChannelId == _selectedAnalysisPointChannelId;
            }

            OnPropertyChanged(nameof(SelectedAnalysisTrack));
        }

        private void ClearSelectedAnalysisPoint()
        {
            _selectedAnalysisPointDwellId = null;
            _selectedAnalysisPointTrackId = null;
            _selectedAnalysisPointChannelId = null;
        }

        private void RefreshSelectedAnalysisDwellPoints()
        {
            SelectedAnalysisDwellPoints.Clear();

            if (_selectedAnalysisDwell == null)
                return;

            foreach (RadarSignalTarget target in _selectedAnalysisDwell.Targets.Where(target => target != null && !string.IsNullOrWhiteSpace(target.TrackId)))
            {
                AnalysisTrackPoint point = CreateAnalysisTrackPoint(_selectedAnalysisDwell, target);
                point.IsSelected = point.DwellId == _selectedAnalysisPointDwellId
                    && point.TrackId == _selectedAnalysisPointTrackId
                    && point.ChannelId == _selectedAnalysisPointChannelId;
                SelectedAnalysisDwellPoints.Add(point);
            }
        }
    }
}
