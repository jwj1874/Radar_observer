using System.Windows.Controls;
using wpf_observer.ViewModels;

namespace wpf_observer.Views
{
    public partial class MainDashboardView : UserControl
    {
        public MainDashboardView()
        {
            InitializeComponent();
            DataContext = new MainDashboardViewModel();
        }
    }
}
