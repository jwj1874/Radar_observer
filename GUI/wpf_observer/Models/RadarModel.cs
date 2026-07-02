using System.Globalization;

namespace wpf_observer.Models
{
    public class RadarModel
    {
        private const double DefaultSectorMinAngleDeg = -40.0;
        private const double DefaultSectorMaxAngleDeg = 40.0;

        public string Name { get; set; }

        public double CanvasWidth { get; set; }

        public double CanvasHeight { get; set; }

        public double PlotCenterX { get; set; }

        public double PlotCenterY { get; set; }

        public double PlotRadiusPixels { get; set; }

        public double SectorMinAngleDeg { get; set; } = DefaultSectorMinAngleDeg;

        public double SectorMaxAngleDeg { get; set; } = DefaultSectorMaxAngleDeg;

        public double MaxDetectionRangeMeters { get; set; }

        public double MidDetectionRangeMeters { get; set; }

        public double NearDetectionRangeMeters { get; set; }

        public double CoreDetectionRangeMeters { get; set; }

        public double NorthLabelX => PlotCenterX - 8.0;

        public double NorthLabelY => PlotCenterY - PlotRadiusPixels + 8.0;

        public double CenterMarkerLeft => PlotCenterX - 7.0;

        public double CenterMarkerTop => PlotCenterY - 7.0;

        public string OuterSectorPathData => CreateSectorPathData(PlotRadiusPixels);

        public string MidSectorPathData => CreateSectorPathData(ToRadiusPixels(MidDetectionRangeMeters));

        public string NearSectorPathData => CreateSectorPathData(ToRadiusPixels(NearDetectionRangeMeters));

        public string CoreSectorPathData => CreateSectorPathData(ToRadiusPixels(CoreDetectionRangeMeters));

        public double SectorCenterLineEndX => PlotCenterX;

        public double SectorCenterLineEndY => PlotCenterY - PlotRadiusPixels;

        public double SectorLeftBoundaryEndX => CalculatePointX(SectorMinAngleDeg, PlotRadiusPixels);

        public double SectorLeftBoundaryEndY => CalculatePointY(SectorMinAngleDeg, PlotRadiusPixels);

        public double SectorRightBoundaryEndX => CalculatePointX(SectorMaxAngleDeg, PlotRadiusPixels);

        public double SectorRightBoundaryEndY => CalculatePointY(SectorMaxAngleDeg, PlotRadiusPixels);

        public double SectorLeftLabelX => CalculatePointX(SectorMinAngleDeg, PlotRadiusPixels + 26.0) - 18.0;

        public double SectorLeftLabelY => CalculatePointY(SectorMinAngleDeg, PlotRadiusPixels + 26.0) - 10.0;

        public double SectorRightLabelX => CalculatePointX(SectorMaxAngleDeg, PlotRadiusPixels + 26.0) - 8.0;

        public double SectorRightLabelY => CalculatePointY(SectorMaxAngleDeg, PlotRadiusPixels + 26.0) - 10.0;

        public double MaxRangeLabelX => PlotCenterX + 10.0;

        public double MaxRangeLabelY => PlotCenterY - PlotRadiusPixels - 8.0;

        public double MidRangeLabelX => PlotCenterX + 10.0;

        public double MidRangeLabelY => PlotCenterY - ToRadiusPixels(MidDetectionRangeMeters) - 8.0;

        public double NearRangeLabelX => PlotCenterX + 10.0;

        public double NearRangeLabelY => PlotCenterY - ToRadiusPixels(NearDetectionRangeMeters) - 8.0;

        public double CoreRangeLabelX => PlotCenterX + 10.0;

        public double CoreRangeLabelY => PlotCenterY - ToRadiusPixels(CoreDetectionRangeMeters) - 8.0;

        public string MaxRangeLabelText => FormatRangeLabel(MaxDetectionRangeMeters);

        public string MidRangeLabelText => FormatRangeLabel(MidDetectionRangeMeters);

        public string NearRangeLabelText => FormatRangeLabel(NearDetectionRangeMeters);

        public string CoreRangeLabelText => FormatRangeLabel(CoreDetectionRangeMeters);

        public double SectorBoundsLeft
        {
            get
            {
                double left = PlotCenterX;
                left = System.Math.Min(left, SectorLeftBoundaryEndX);
                left = System.Math.Min(left, SectorRightBoundaryEndX);
                return left;
            }
        }

        public double SectorBoundsTop
        {
            get
            {
                double top = PlotCenterY;
                top = System.Math.Min(top, SectorCenterLineEndY);
                top = System.Math.Min(top, SectorLeftBoundaryEndY);
                top = System.Math.Min(top, SectorRightBoundaryEndY);
                return top;
            }
        }

        public double SectorBoundsRight
        {
            get
            {
                double right = PlotCenterX;
                right = System.Math.Max(right, SectorLeftBoundaryEndX);
                right = System.Math.Max(right, SectorRightBoundaryEndX);
                return right;
            }
        }

        public double SectorBoundsBottom => PlotCenterY;

        public double SectorBoundsWidth => SectorBoundsRight - SectorBoundsLeft;

        public double SectorBoundsHeight => SectorBoundsBottom - SectorBoundsTop;

        private double ToRadiusPixels(double rangeMeters)
        {
            if (MaxDetectionRangeMeters <= 0.0)
                return 0.0;

            return PlotRadiusPixels * (rangeMeters / MaxDetectionRangeMeters);
        }

        private string CreateSectorPathData(double radius)
        {
            if (radius <= 0.0)
                return string.Empty;

            double startX = CalculatePointX(SectorMinAngleDeg, radius);
            double startY = CalculatePointY(SectorMinAngleDeg, radius);
            double endX = CalculatePointX(SectorMaxAngleDeg, radius);
            double endY = CalculatePointY(SectorMaxAngleDeg, radius);

            return string.Format(
                CultureInfo.InvariantCulture,
                "M {0:0.###},{1:0.###} L {2:0.###},{3:0.###} A {4:0.###},{4:0.###} 0 0 1 {5:0.###},{6:0.###} Z",
                PlotCenterX,
                PlotCenterY,
                startX,
                startY,
                radius,
                endX,
                endY);
        }

        private double CalculatePointX(double phiDeg, double radius)
        {
            return PlotCenterX + System.Math.Sin(phiDeg * System.Math.PI / 180.0) * radius;
        }

        private double CalculatePointY(double phiDeg, double radius)
        {
            return PlotCenterY - System.Math.Cos(phiDeg * System.Math.PI / 180.0) * radius;
        }

        private static string FormatRangeLabel(double rangeMeters)
        {
            if (rangeMeters >= 1000.0)
                return $"{rangeMeters / 1000.0:0.##} km";

            return $"{rangeMeters:0} m";
        }
    }
}
