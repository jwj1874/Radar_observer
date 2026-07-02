using System;
using System.Windows;
using System.Windows.Controls;
using System.Windows.Input;
using System.Windows.Media;
using wpf_observer.Models;
using wpf_observer.ViewModels;

namespace wpf_observer.Views
{
    public partial class AnalysisTrackMapView : UserControl
    {
        private Point _startPoint;
        private Point _origin;
        private bool _isDragging = false;
        private bool _hasUserInteracted;

        public bool IsExpanded { get; set; }

        public AnalysisTrackMapView()
        {
            InitializeComponent();
            Loaded += AnalysisTrackMapView_Loaded;
            SizeChanged += AnalysisTrackMapView_SizeChanged;
        }

        private void AnalysisTrackMapView_Loaded(object sender, RoutedEventArgs e)
        {
            ApplyInitialViewport();
        }

        private void AnalysisTrackMapView_SizeChanged(object sender, SizeChangedEventArgs e)
        {
            if (!_hasUserInteracted)
            {
                ApplyInitialViewport();
                return;
            }

            ClampTranslation();
        }

        private void ScrollViewer_PreviewMouseWheel(object sender, MouseWheelEventArgs e)
        {
            double zoomStep = 0.1;
            double minScale = 0.5;
            double maxScale = 5.0;

            double currentScale = MapScaleTransform.ScaleX;
            double newScale = currentScale;

            if (e.Delta > 0)
                newScale += zoomStep;
            else
                newScale -= zoomStep;

            if (newScale < minScale)
                newScale = minScale;

            if (newScale > maxScale)
                newScale = maxScale;

            if (Math.Abs(newScale - currentScale) < double.Epsilon)
            {
                e.Handled = true;
                return;
            }

            Point viewportCenter = new Point(
                MapScrollViewer.ActualWidth * 0.5,
                MapScrollViewer.ActualHeight * 0.5);
            Point contentPointAtViewportCenter = new Point(
                (viewportCenter.X - MapTranslateTransform.X) / currentScale,
                (viewportCenter.Y - MapTranslateTransform.Y) / currentScale);

            _hasUserInteracted = true;
            MapScaleTransform.ScaleX = newScale;
            MapScaleTransform.ScaleY = newScale;
            MapTranslateTransform.X = viewportCenter.X - (contentPointAtViewportCenter.X * newScale);
            MapTranslateTransform.Y = viewportCenter.Y - (contentPointAtViewportCenter.Y * newScale);

            ClampTranslation();
            e.Handled = true;
        }

        private void MapRoot_MouseLeftButtonDown(object sender, MouseButtonEventArgs e)
        {
            if (e.ClickCount != 2)
                return;

            AnalysisDashboardView parent = FindParent<AnalysisDashboardView>(this);
            if (parent == null)
                return;

            if (IsExpanded)
                parent.CloseExpandedMap();
            else
                parent.ShowExpandedMap(this);

            e.Handled = true;
        }

        private void MapCanvas_MouseLeftButtonDown(object sender, MouseButtonEventArgs e)
        {
            _hasUserInteracted = true;
            _isDragging = true;
            _startPoint = e.GetPosition(MapScrollViewer);

            _origin = new Point(
                MapTranslateTransform.X,
                MapTranslateTransform.Y);

            MapCanvas.CaptureMouse();
            Cursor = Cursors.Hand;
        }

        private void MapCanvas_MouseMove(object sender, MouseEventArgs e)
        {
            if (!_isDragging)
                return;

            Point currentPoint = e.GetPosition(MapScrollViewer);
            Vector delta = currentPoint - _startPoint;

            MapTranslateTransform.X = _origin.X + delta.X;
            MapTranslateTransform.Y = _origin.Y + delta.Y;

            ClampTranslation();
        }

        private void MapCanvas_MouseLeftButtonUp(object sender, MouseEventArgs e)
        {
            EndDrag();
        }

        private void EndDrag()
        {
            _isDragging = false;
            MapCanvas.ReleaseMouseCapture();
            Cursor = Cursors.Arrow;
        }

        private void ClampTranslation()
        {
            double scale = MapScaleTransform.ScaleX;

            double scaledWidth = MapCanvas.Width * scale;
            double scaledHeight = MapCanvas.Height * scale;

            double viewportWidth = MapScrollViewer.ActualWidth;
            double viewportHeight = MapScrollViewer.ActualHeight;

            if (viewportWidth <= 0 || viewportHeight <= 0)
                return;

            double minX;
            double maxX;
            double minY;
            double maxY;

            if (scaledWidth <= viewportWidth)
            {
                double centerX = (viewportWidth - scaledWidth) / 2.0;
                minX = centerX;
                maxX = centerX;
            }
            else
            {
                minX = viewportWidth - scaledWidth;
                maxX = 0;
            }

            if (scaledHeight <= viewportHeight)
            {
                double centerY = (viewportHeight - scaledHeight) / 2.0;
                minY = centerY;
                maxY = centerY;
            }
            else
            {
                minY = viewportHeight - scaledHeight;
                maxY = 0;
            }

            MapTranslateTransform.X = Clamp(MapTranslateTransform.X, minX, maxX);
            MapTranslateTransform.Y = Clamp(MapTranslateTransform.Y, minY, maxY);
        }

        private void ApplyInitialViewport()
        {
            double viewportWidth = MapScrollViewer.ActualWidth;
            double viewportHeight = MapScrollViewer.ActualHeight;

            if (viewportWidth <= 0 || viewportHeight <= 0 || MapCanvas.Width <= 0 || MapCanvas.Height <= 0)
                return;

            double minScale = 0.5;
            double maxScale = 5.0;
            RadarModel radar = GetRadarModel();

            if (radar == null)
            {
                double fallbackFitScaleX = viewportWidth / MapCanvas.Width;
                double fallbackFitScaleY = viewportHeight / MapCanvas.Height;
                double fallbackScale = Math.Max(minScale, Math.Min(fallbackFitScaleX, fallbackFitScaleY));
                MapScaleTransform.ScaleX = fallbackScale;
                MapScaleTransform.ScaleY = fallbackScale;
                MapTranslateTransform.X = (viewportWidth - (MapCanvas.Width * fallbackScale)) / 2.0;
                MapTranslateTransform.Y = (viewportHeight - (MapCanvas.Height * fallbackScale)) / 2.0;
                ClampTranslation();
                return;
            }

            const double horizontalPadding = 36.0;
            const double verticalPadding = 28.0;

            double targetWidth = Math.Max(1.0, radar.SectorBoundsWidth);
            double targetHeight = Math.Max(1.0, radar.SectorBoundsHeight);
            double fitScaleX = (viewportWidth - horizontalPadding * 2.0) / targetWidth;
            double fitScaleY = (viewportHeight - verticalPadding * 2.0) / targetHeight;
            double initialScale = Math.Max(minScale, Math.Min(maxScale, Math.Min(fitScaleX, fitScaleY)));

            MapScaleTransform.ScaleX = initialScale;
            MapScaleTransform.ScaleY = initialScale;

            double sectorCenterX = radar.SectorBoundsLeft + radar.SectorBoundsWidth / 2.0;
            double sectorCenterY = radar.SectorBoundsTop + radar.SectorBoundsHeight / 2.0;
            MapTranslateTransform.X = viewportWidth / 2.0 - (sectorCenterX * initialScale);
            MapTranslateTransform.Y = viewportHeight / 2.0 - (sectorCenterY * initialScale);

            ClampTranslation();
        }

        private RadarModel GetRadarModel()
        {
            if (DataContext is MainDashboardViewModel viewModel)
                return viewModel.OperationRadar;

            return null;
        }

        private double Clamp(double value, double min, double max)
        {
            return Math.Max(min, Math.Min(max, value));
        }

        private static T FindParent<T>(DependencyObject child) where T : DependencyObject
        {
            DependencyObject current = child;

            while (current != null)
            {
                if (current is T found)
                    return found;

                current = VisualTreeHelper.GetParent(current);
            }

            return null;
        }
    }
}
