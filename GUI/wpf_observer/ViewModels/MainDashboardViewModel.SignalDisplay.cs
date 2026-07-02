using System;
using System.Collections.Generic;
using System.Linq;
using System.Windows;
using System.Windows.Media;
using wpf_observer.Models;

namespace wpf_observer.ViewModels
{
    public partial class MainDashboardViewModel
    {
        private const int ProcessingTimelineCapacity = 40;
        private const uint ProcessingTimelineResetDwellId = 1;
        private const double ProcessingTimelineWidth = 320.0;
        private const double ProcessingTimelineHeight = 180.0;
        private const double ProcessingTimelinePaddingLeft = 12.0;
        private const double ProcessingTimelinePaddingRight = 12.0;
        private const double ProcessingTimelinePaddingTop = 12.0;
        private const double ProcessingTimelinePaddingBottom = 12.0;
        private const double ProcessingTimelinePeakPlacementRatio = 0.82;
        private const double ProcessingTimelineMinimumUpperBoundMilliseconds = 100.0;
        private readonly List<RadarSignalFrame> _processingTimelineFrames = new List<RadarSignalFrame>();

        public string LatestSignalThetaText => !_hasDisplayAngles
            ? "THETA --"
            : $"THETA {_displayThetaDeg:0.0} deg";

        public string LatestSignalPhiText => !_hasDisplayAngles
            ? "PHI --"
            : $"PHI {_displayPhiDeg:0.0} deg";

        public double SweepLineStartX => OperationRadar.PlotCenterX;

        public double SweepLineStartY => OperationRadar.PlotCenterY;

        public double SweepLineEndX => !_hasDisplayAngles
            ? OperationRadar.PlotCenterX
            : OperationRadar.PlotCenterX + Math.Sin(_displayPhiDeg * Math.PI / 180.0) * OperationRadar.PlotRadiusPixels;

        public double SweepLineEndY => !_hasDisplayAngles
            ? OperationRadar.PlotCenterY - OperationRadar.PlotRadiusPixels
            : OperationRadar.PlotCenterY - Math.Cos(_displayPhiDeg * Math.PI / 180.0) * OperationRadar.PlotRadiusPixels;

        public double PcTimeMilliseconds => (_latestSignalFrame?.PcTime ?? 0.0) * 1000.0;

        public double MtiTimeMilliseconds => (_latestSignalFrame?.MtiTime ?? 0.0) * 1000.0;

        public double MtdTimeMilliseconds => (_latestSignalFrame?.MtdTime ?? 0.0) * 1000.0;

        public double CfarTimeMilliseconds => (_latestSignalFrame?.CfarTime ?? 0.0) * 1000.0;

        public double ClusterTimeMilliseconds => (_latestSignalFrame?.ClusterTime ?? 0.0) * 1000.0;

        public double TotalProcessingTimeMilliseconds =>
            PcTimeMilliseconds +
            MtiTimeMilliseconds +
            MtdTimeMilliseconds +
            CfarTimeMilliseconds +
            ClusterTimeMilliseconds;

        public double MaxProcessingTimeMilliseconds
        {
            get
            {
                double max = PcTimeMilliseconds;
                if (MtiTimeMilliseconds > max)
                    max = MtiTimeMilliseconds;
                if (MtdTimeMilliseconds > max)
                    max = MtdTimeMilliseconds;
                if (CfarTimeMilliseconds > max)
                    max = CfarTimeMilliseconds;
                if (ClusterTimeMilliseconds > max)
                    max = ClusterTimeMilliseconds;
                return max;
            }
        }

        public double ProcessingTimelineCanvasWidth => ProcessingTimelineWidth;

        public double ProcessingTimelineCanvasHeight => ProcessingTimelineHeight;

        public PointCollection ProcessingTimelinePolylinePoints
        {
            get
            {
                var points = new PointCollection();
                foreach (ProcessingTimelinePoint point in ProcessingTimelinePoints)
                {
                    points.Add(new Point(point.X, point.Y));
                }

                return points;
            }
        }

        public PointCollection ProcessingTotalTimelinePolylinePoints
        {
            get
            {
                var points = new PointCollection();
                foreach (ProcessingTimelinePoint point in ProcessingTotalTimelinePoints)
                {
                    points.Add(new Point(point.X, point.Y));
                }

                return points;
            }
        }

        public double ProcessingTimelineAverageMilliseconds
        {
            get
            {
                if (ProcessingTimelinePoints.Count == 0)
                    return 0.0;

                return ProcessingTimelinePoints.Average(point => point.TotalMilliseconds);
            }
        }

        public double ProcessingTimelineAverageTotalProcessingMilliseconds
        {
            get
            {
                if (_processingTimelineFrames.Count == 0)
                    return 0.0;

                return _processingTimelineFrames.Average(GetTotalProcessingTimeMilliseconds);
            }
        }

        public string ProcessingTimelineAverageText =>
            $"AVG {ProcessingTimelineAverageMilliseconds:0.000} ms / {ProcessingTimelineAverageTotalProcessingMilliseconds:0.000} ms";

        public string ProcessingTimelineRangeText
        {
            get
            {
                if (ProcessingTimelinePoints.Count == 0)
                    return "DWELL -- to --";

                return $"DWELL {ProcessingTimelinePoints[0].DwellId:000000} to {ProcessingTimelinePoints[ProcessingTimelinePoints.Count - 1].DwellId:000000}";
            }
        }

        public double ProcessingTimelinePeakMilliseconds
        {
            get
            {
                if (ProcessingTimelinePoints.Count == 0)
                    return 0.0;

                return ProcessingTimelinePoints.Max(point => point.TotalMilliseconds);
            }
        }

        public double ProcessingTimelinePeakTotalProcessingMilliseconds
        {
            get
            {
                if (ProcessingTotalTimelinePoints.Count == 0)
                    return 0.0;

                return ProcessingTotalTimelinePoints.Max(point => point.TotalMilliseconds);
            }
        }

        public string ProcessingTimelinePeakText =>
            $"PEAK {ProcessingTimelinePeakMilliseconds:0.000} ms / {ProcessingTimelinePeakTotalProcessingMilliseconds:0.000} ms";

        private void UpdateDisplayAngles(RadarSignalFrame frame)
        {
            _displayThetaDeg = frame.ThetaDeg;
            _displayPhiDeg = frame.PhiDeg;
            _hasDisplayAngles = true;
        }

        private void RebuildProcessingTimeline()
        {
            IReadOnlyList<RadarSignalFrame> recentFrames = _processingTimelineFrames.ToArray();

            ProcessingTimelinePoints.Clear();
            ProcessingTotalTimelinePoints.Clear();
            if (recentFrames.Count < 2)
                return;

            double plotWidth = ProcessingTimelineWidth - ProcessingTimelinePaddingLeft - ProcessingTimelinePaddingRight;
            double plotHeight = ProcessingTimelineHeight - ProcessingTimelinePaddingTop - ProcessingTimelinePaddingBottom;
            double[] totalValues = recentFrames
                .Skip(1)
                .Select((frame, index) => GetSignalIntervalMilliseconds(recentFrames[index], frame))
                .ToArray();
            double[] processingTotalValues = recentFrames
                .Skip(1)
                .Select(GetTotalProcessingTimeMilliseconds)
                .ToArray();
            double intervalUpperBound = GetStableTimelineUpperBound(totalValues.DefaultIfEmpty(0.0).Max());
            double processingLowerBound = processingTotalValues.DefaultIfEmpty(0.0).Min();
            if (processingLowerBound < 0.0)
                processingLowerBound = 0.0;

            double valueRange = intervalUpperBound - processingLowerBound;
            if (valueRange <= 0.0)
            {
                processingLowerBound = 0.0;
                valueRange = intervalUpperBound;
            }

            int intervalCount = recentFrames.Count - 1;
            for (int index = 1; index < recentFrames.Count; index++)
            {
                RadarSignalFrame frame = recentFrames[index];
                double totalMilliseconds = GetSignalIntervalMilliseconds(recentFrames[index - 1], frame);
                double processingMilliseconds = GetTotalProcessingTimeMilliseconds(frame);
                double x = ProcessingTimelinePaddingLeft;
                if (intervalCount > 1)
                    x += plotWidth * (index - 1) / (intervalCount - 1);

                double intervalNormalizedY = (totalMilliseconds - processingLowerBound) / valueRange;
                if (intervalNormalizedY < 0.0)
                    intervalNormalizedY = 0.0;
                if (intervalNormalizedY > 1.0)
                    intervalNormalizedY = 1.0;
                double intervalY = ProcessingTimelinePaddingTop + (plotHeight * (1.0 - intervalNormalizedY));

                double processingNormalizedY = (processingMilliseconds - processingLowerBound) / valueRange;
                if (processingNormalizedY < 0.0)
                    processingNormalizedY = 0.0;
                if (processingNormalizedY > 1.0)
                    processingNormalizedY = 1.0;
                double processingY = ProcessingTimelinePaddingTop + (plotHeight * (1.0 - processingNormalizedY));

                ProcessingTimelinePoints.Add(new ProcessingTimelinePoint
                {
                    DwellId = frame.DwellId,
                    TotalMilliseconds = totalMilliseconds,
                    DisplayText = $"{totalMilliseconds:0.000} ms",
                    X = x,
                    Y = intervalY,
                    IsLatest = index == recentFrames.Count - 1
                });

                ProcessingTotalTimelinePoints.Add(new ProcessingTimelinePoint
                {
                    DwellId = frame.DwellId,
                    TotalMilliseconds = processingMilliseconds,
                    DisplayText = $"{processingMilliseconds:0.000} ms",
                    X = x,
                    Y = processingY,
                    IsLatest = index == recentFrames.Count - 1
                });
            }
        }

        private void AppendProcessingTimelineFrame(RadarSignalFrame frame)
        {
            if (frame == null)
                return;

            if (frame.DwellId == ProcessingTimelineResetDwellId)
                _processingTimelineFrames.Clear();

            _processingTimelineFrames.Add(CloneProcessingTimelineFrame(frame));
            if (_processingTimelineFrames.Count <= ProcessingTimelineCapacity)
                return;

            _processingTimelineFrames.RemoveAt(0);
        }

        private static RadarSignalFrame CloneProcessingTimelineFrame(RadarSignalFrame source)
        {
            return new RadarSignalFrame
            {
                DwellId = source.DwellId,
                TargetNum = source.TargetNum,
                ThetaDeg = source.ThetaDeg,
                PhiDeg = source.PhiDeg,
                PcTime = source.PcTime,
                MtiTime = source.MtiTime,
                MtdTime = source.MtdTime,
                CfarTime = source.CfarTime,
                ClusterTime = source.ClusterTime,
                ReceivedAtUtc = source.ReceivedAtUtc
            };
        }

        private static double GetTotalProcessingTimeMilliseconds(RadarSignalFrame frame)
        {
            if (frame == null)
                return 0.0;

            return (frame.PcTime + frame.MtiTime + frame.MtdTime + frame.CfarTime + frame.ClusterTime) * 1000.0;
        }

        private static double GetStableTimelineUpperBound(double peakMilliseconds)
        {
            double normalizedPeak = Math.Max(peakMilliseconds, ProcessingTimelineMinimumUpperBoundMilliseconds);
            double paddedPeak = normalizedPeak / ProcessingTimelinePeakPlacementRatio;

            double step;
            if (paddedPeak <= 200.0)
                step = 20.0;
            else if (paddedPeak <= 500.0)
                step = 50.0;
            else if (paddedPeak <= 1000.0)
                step = 100.0;
            else
                step = 250.0;

            return Math.Ceiling(paddedPeak / step) * step;
        }

        private static double GetSignalIntervalMilliseconds(RadarSignalFrame previousFrame, RadarSignalFrame currentFrame)
        {
            if (previousFrame == null || currentFrame == null)
                return 0.0;

            if (previousFrame.ReceivedAtUtc == default(DateTime) || currentFrame.ReceivedAtUtc == default(DateTime))
                return 0.0;

            return Math.Max(0.0, (currentFrame.ReceivedAtUtc - previousFrame.ReceivedAtUtc).TotalMilliseconds);
        }

        private void RaiseSignalDisplayChanged()
        {
            RebuildProcessingTimeline();
            OnPropertyChanged(nameof(LatestSignalThetaText));
            OnPropertyChanged(nameof(LatestSignalPhiText));
            OnPropertyChanged(nameof(SweepLineStartX));
            OnPropertyChanged(nameof(SweepLineStartY));
            OnPropertyChanged(nameof(SweepLineEndX));
            OnPropertyChanged(nameof(SweepLineEndY));
            OnPropertyChanged(nameof(PcTimeMilliseconds));
            OnPropertyChanged(nameof(MtiTimeMilliseconds));
            OnPropertyChanged(nameof(MtdTimeMilliseconds));
            OnPropertyChanged(nameof(CfarTimeMilliseconds));
            OnPropertyChanged(nameof(ClusterTimeMilliseconds));
            OnPropertyChanged(nameof(TotalProcessingTimeMilliseconds));
            OnPropertyChanged(nameof(MaxProcessingTimeMilliseconds));
            OnPropertyChanged(nameof(ProcessingTimelineCanvasWidth));
            OnPropertyChanged(nameof(ProcessingTimelineCanvasHeight));
            OnPropertyChanged(nameof(ProcessingTimelinePolylinePoints));
            OnPropertyChanged(nameof(ProcessingTotalTimelinePolylinePoints));
            OnPropertyChanged(nameof(ProcessingTimelineAverageMilliseconds));
            OnPropertyChanged(nameof(ProcessingTimelineAverageTotalProcessingMilliseconds));
            OnPropertyChanged(nameof(ProcessingTimelineAverageText));
            OnPropertyChanged(nameof(ProcessingTimelineRangeText));
            OnPropertyChanged(nameof(ProcessingTimelinePeakMilliseconds));
            OnPropertyChanged(nameof(ProcessingTimelinePeakTotalProcessingMilliseconds));
            OnPropertyChanged(nameof(ProcessingTimelinePeakText));
        }
    }
}
