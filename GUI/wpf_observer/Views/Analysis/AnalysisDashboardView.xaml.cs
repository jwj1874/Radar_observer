using System.Windows;
using System.Windows.Controls;

namespace wpf_observer.Views
{
    public partial class AnalysisDashboardView : UserControl
    {
        public AnalysisDashboardView()
        {
            InitializeComponent();
        }

        public void ShowExpandedRadar(AnalysisDwellGraphView source)
        {
            CloseExpandedMap();
            ExpandedRadarPanel.PanelType = source.PanelType;
            ExpandedRadarPanel.DataContext = source.DataContext;
            ExpandedRadarOverlay.Visibility = Visibility.Visible;
        }

        public void CloseExpandedRadar()
        {
            ExpandedRadarOverlay.Visibility = Visibility.Collapsed;
            ExpandedRadarPanel.DataContext = null;
        }

        public void ShowExpandedMap(AnalysisTrackMapView source)
        {
            CloseExpandedRadar();
            ExpandedMapView.DataContext = source.DataContext;
            ExpandedMapOverlay.Visibility = Visibility.Visible;
        }

        public void CloseExpandedMap()
        {
            ExpandedMapOverlay.Visibility = Visibility.Collapsed;
            ExpandedMapView.DataContext = null;
        }
    }
}
