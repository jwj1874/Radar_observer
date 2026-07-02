using HelixToolkit.Wpf;
using System;
using System.Diagnostics;
using System.IO;
using System.Linq;
using System.Windows;
using System.Windows.Controls;
using System.Windows.Media;
using System.Windows.Media.Imaging;
using System.Windows.Media.Media3D;
using wpf_observer.Services;
using wpf_observer.ViewModels;

namespace wpf_observer.Views
{
    public enum RadarPanelType
    {
        Raw,
        PulseCompression,
        DopplerMap,
        CfarThreshold
    }

    public partial class AnalysisDwellGraphView : UserControl
    {
        private const int DefaultNumFastTime = 256;
        private const int DefaultNumPulses = 128;
        private const int MaxRenderedDetectionPoints = 2000;
        private const double XNormMin = -70.0;
        private const double XNormMax = 70.0;
        private const double YNormMin = -180.0;
        private const double YNormMax = 180.0;
        private const double ZNormMin = 0.0;
        private const double ZNormMax = 35.0;

        public static readonly DependencyProperty IsExpandedProperty = DependencyProperty.Register(
            "IsExpanded",
            typeof(bool),
            typeof(AnalysisDwellGraphView),
            new PropertyMetadata(false));

        public bool IsExpanded
        {
            get { return (bool)GetValue(IsExpandedProperty); }
            set { SetValue(IsExpandedProperty, value); }
        }

        public static readonly DependencyProperty DwellIdProperty = DependencyProperty.Register(
            "DwellId",
            typeof(uint?),
            typeof(AnalysisDwellGraphView),
            new PropertyMetadata(null, OnGraphInputChanged));

        public uint? DwellId
        {
            get { return (uint?)GetValue(DwellIdProperty); }
            set { SetValue(DwellIdProperty, value); }
        }

        public static readonly DependencyProperty RefreshTokenProperty = DependencyProperty.Register(
            "RefreshToken",
            typeof(int),
            typeof(AnalysisDwellGraphView),
            new PropertyMetadata(0, OnGraphInputChanged));

        public int RefreshToken
        {
            get { return (int)GetValue(RefreshTokenProperty); }
            set { SetValue(RefreshTokenProperty, value); }
        }

        public static readonly DependencyProperty PanelTypeProperty =
            DependencyProperty.Register(
                "PanelType",
                typeof(RadarPanelType),
                typeof(AnalysisDwellGraphView),
                new PropertyMetadata(RadarPanelType.Raw, OnPanelTypeChanged));

        public RadarPanelType PanelType
        {
            get { return (RadarPanelType)GetValue(PanelTypeProperty); }
            set { SetValue(PanelTypeProperty, value); }
        }

        public AnalysisDwellGraphView()
        {
            InitializeComponent();
            Loaded += AnalysisDwellGraphView_Loaded;
            IsVisibleChanged += AnalysisDwellGraphView_IsVisibleChanged;
        }

        private void AnalysisDwellGraphView_Loaded(object sender, RoutedEventArgs e)
        {
            Loaded -= AnalysisDwellGraphView_Loaded;
            ConfigurePanel();
            LoadGraph();
        }

        private void AnalysisDwellGraphView_IsVisibleChanged(object sender, DependencyPropertyChangedEventArgs e)
        {
            if (!IsVisible)
                return;

            LoadGraph();
        }

        private void ConfigurePanel()
        {
            string panelTitle;
            string zAxisLabel;

            switch (PanelType)
            {
                case RadarPanelType.Raw:
                    panelTitle = "RAW SIGNAL";
                    zAxisLabel = "Z: Power (dB)";
                    break;
                case RadarPanelType.PulseCompression:
                    panelTitle = "PULSE COMPRESSION";
                    zAxisLabel = "Z: Power (dB)";
                    break;
                case RadarPanelType.DopplerMap:
                    panelTitle = "DOPPLER MAP";
                    zAxisLabel = "Z: Power (dB)";
                    break;
                case RadarPanelType.CfarThreshold:
                    panelTitle = "CFAR THRESHOLD";
                    zAxisLabel = "Z: Threshold (dB)";
                    break;
                default:
                    panelTitle = "GRAPH";
                    zAxisLabel = "Z: Value";
                    break;
            }

            AxisInfoTitleText.Text = panelTitle;
            AxisInfoDimensionsText.Text = "FAST -- / PULSE --";
            AxisInfoXAxisText.Text = "X: Pulse Index";
            AxisInfoYAxisText.Text = "Y: Fast-Time Index";
            AxisInfoZAxisText.Text = zAxisLabel;
        }

        private void LoadGraph()
        {
            Stopwatch totalStopwatch = Stopwatch.StartNew();

            try
            {
                if (!IsVisible)
                    return;

                MainDashboardViewModel viewModel = DataContext as MainDashboardViewModel;
                if (viewModel != null && !viewModel.IsAnalysisMode)
                    return;

                if (!DwellId.HasValue)
                {
                    ShowGraphUnavailable("No dwell selected");
                    return;
                }

                uint dwellId = DwellId.Value;
                string baseDir = Path.Combine(AppDomain.CurrentDomain.BaseDirectory, "Resources", "data");
                var graphStore = new DwellGraphFileStoreService(baseDir);
                if (!graphStore.TryGetGraphDimensions(dwellId, out int numFastTime, out int numPulses))
                {
                    numFastTime = DefaultNumFastTime;
                    numPulses = DefaultNumPulses;
                }

                UpdateAxisInfo(numFastTime, numPulses);

                GraphViewport.Children.Clear();
                GraphViewport.Children.Add(new DefaultLights());
                LogElapsed($"panel {PanelType} viewport reset", totalStopwatch);

                switch (PanelType)
                {
                    case RadarPanelType.Raw:
                        LoadRawGraph(graphStore, dwellId, numFastTime, numPulses);
                        break;
                    case RadarPanelType.PulseCompression:
                        LoadPcGraph(graphStore, dwellId, numFastTime, numPulses);
                        break;
                    case RadarPanelType.DopplerMap:
                        LoadDopplerGraph(graphStore, dwellId, numFastTime, numPulses);
                        break;
                    case RadarPanelType.CfarThreshold:
                        LoadThresholdGraph(graphStore, dwellId, numFastTime, numPulses);
                        break;
                }

                Stopwatch cameraStopwatch = Stopwatch.StartNew();
                SetDefaultFitCamera();
                LogElapsed($"panel camera setup", cameraStopwatch);
                LogElapsed($"panel {PanelType} total load and render", totalStopwatch);
            }
            catch (Exception ex)
            {
                ShowGraphUnavailable(ex.Message);
                if (ex is FileNotFoundException)
                    return;

                string failureMessage = $"[AnalysisDwellGraphView] panel {PanelType} graph load failed: {ex}";
                Console.WriteLine(failureMessage);
                Debug.WriteLine(failureMessage);
            }
        }

        private void LoadRawGraph(DwellGraphFileStoreService graphStore, uint dwellId, int numFastTime, int numPulses)
        {
            Stopwatch stopwatch = Stopwatch.StartNew();
            string path = graphStore.GetGraphFilePath(dwellId, DwellGraphKind.RawSignalPower);
            if (!File.Exists(path))
            {
                ShowGraphUnavailable($"Raw graph missing for dwell {dwellId}");
                return;
            }

            double[,] sigPower = ReadBinMatrixRaw(
                path,
                numFastTime, numPulses);

            double[,] sigPowerDb = ToDb(sigPower);

            int rows = sigPower.GetLength(0); // fast-time
            int cols = sigPower.GetLength(1); // pulse

            double[] pulseAxis = Enumerable.Range(0, cols)
                                           .Select(i => (double)i)
                                           .ToArray();

            double[] fastTimeAxis = Enumerable.Range(0, rows)
                                              .Select(i => (double)i)
                                              .ToArray();

            LogElapsed("raw graph data preparation", stopwatch);

            Stopwatch renderStopwatch = Stopwatch.StartNew();
            RenderSurface(pulseAxis, fastTimeAxis, sigPowerDb);
            LogElapsed("raw graph render", renderStopwatch);
        }

        private void LoadPcGraph(DwellGraphFileStoreService graphStore, uint dwellId, int numFastTime, int numPulses)
        {
            Stopwatch stopwatch = Stopwatch.StartNew();
            string path = graphStore.GetGraphFilePath(dwellId, DwellGraphKind.PulseCompression);
            if (!File.Exists(path))
            {
                ShowGraphUnavailable($"Pulse compression graph missing for dwell {dwellId}");
                return;
            }

            double[,] sigPower = ReadBinMatrixRaw(
                path,
                numFastTime, numPulses);

            double[,] sigPowerDb = ToDb(sigPower);

            int rows = sigPower.GetLength(0);
            int cols = sigPower.GetLength(1);

            double[] pulseAxis = Enumerable.Range(0, cols)
                                           .Select(i => (double)i)
                                           .ToArray();

            double[] fastTimeAxis = Enumerable.Range(0, rows)
                                              .Select(i => (double)i)
                                              .ToArray();

            LogElapsed("pulse compression preparation", stopwatch);

            Stopwatch renderStopwatch = Stopwatch.StartNew();
            RenderSurface(pulseAxis, fastTimeAxis, sigPowerDb);
            LogElapsed("pulse compression render", renderStopwatch);
        }

        private void LoadDopplerGraph(DwellGraphFileStoreService graphStore, uint dwellId, int numFastTime, int numPulses)
        {
            Stopwatch stopwatch = Stopwatch.StartNew();
            string path = graphStore.GetGraphFilePath(dwellId, DwellGraphKind.DopplerPowerMap);
            if (!File.Exists(path))
            {
                ShowGraphUnavailable($"Doppler graph missing for dwell {dwellId}");
                return;
            }

            double[,] powerMap = ReadBinMatrixRaw(
                path,
                numFastTime, numPulses);

            double[,] powerMapDb = ToDb(powerMap);

            int rows = powerMap.GetLength(0); // fast-time
            int cols = powerMap.GetLength(1); // pulse

            double[] pulseAxis = Enumerable.Range(0, cols)
                                           .Select(i => (double)i)
                                           .ToArray();

            double[] fastTimeAxis = Enumerable.Range(0, rows)
                                              .Select(i => (double)i)
                                              .ToArray();

            LogElapsed("doppler graph data preparation", stopwatch);

            Stopwatch renderStopwatch = Stopwatch.StartNew();
            string maskPath = graphStore.GetGraphFilePath(dwellId, DwellGraphKind.DetectionMask);
            if (File.Exists(maskPath))
            {
                bool[,] detectionMask = ReadBinBoolMatrixRaw(maskPath, numFastTime, numPulses);
                RenderSurface(pulseAxis, fastTimeAxis, powerMapDb, detectionMask);
            }
            else
            {
                RenderSurface(pulseAxis, fastTimeAxis, powerMapDb);
            }
            LogElapsed("doppler graph render", renderStopwatch);
        }

        private void LoadThresholdGraph(DwellGraphFileStoreService graphStore, uint dwellId, int numFastTime, int numPulses)
        {
            Stopwatch stopwatch = Stopwatch.StartNew();
            string path = graphStore.GetGraphFilePath(dwellId, DwellGraphKind.CfarThresholdMap);
            if (!File.Exists(path))
            {
                ShowGraphUnavailable($"CFAR threshold graph missing for dwell {dwellId}");
                return;
            }

            double[,] threshold = ReadBinMatrixRaw(
                path,
                numFastTime, numPulses);

            double[,] thresholdDb = ToDb(threshold);

            int rows = threshold.GetLength(0); // fast-time
            int cols = threshold.GetLength(1); // pulse

            double[] pulseAxis = Enumerable.Range(0, cols)
                                           .Select(i => (double)i)
                                           .ToArray();

            double[] fastTimeAxis = Enumerable.Range(0, rows)
                                              .Select(i => (double)i)
                                              .ToArray();

            LogElapsed("threshold graph data preparation", stopwatch);

            Stopwatch renderStopwatch = Stopwatch.StartNew();
            RenderSurface(pulseAxis, fastTimeAxis, thresholdDb);
            LogElapsed("threshold graph render", renderStopwatch);
        }


        private void RenderSurface(double[] xAxis, double[] yAxis, double[,] powerMap)
        {
            Stopwatch stopwatch = Stopwatch.StartNew();

            GraphViewport.Children.Add(new ModelVisual3D
            {
                Content = BuildColoredSurfaceModel(xAxis, yAxis, powerMap)
            });

            AddAxes(xAxis, yAxis, powerMap);
            LogElapsed($"render surface {powerMap.GetLength(0)}x{powerMap.GetLength(1)}", stopwatch);
        }

        private void RenderSurface(double[] xAxis, double[] yAxis, double[,] powerMap, bool[,] detMask)
        {
            Stopwatch stopwatch = Stopwatch.StartNew();

            GraphViewport.Children.Add(new ModelVisual3D
            {
                Content = BuildColoredSurfaceModel(xAxis, yAxis, powerMap)
            });

            AddDetectionPoints(xAxis, yAxis, powerMap, detMask);
            AddAxes(xAxis, yAxis, powerMap);
            LogElapsed($"render surface+detections {powerMap.GetLength(0)}x{powerMap.GetLength(1)}", stopwatch);
        }

        private Model3DGroup BuildColoredSurfaceModel(double[] xAxis, double[] yAxis, double[,] powerMap)
        {
            Stopwatch stopwatch = Stopwatch.StartNew();
            int rows = powerMap.GetLength(0);
            int cols = powerMap.GetLength(1);

            double xMin = GetMin(xAxis);
            double xMax = GetMax(xAxis);
            double yMin = GetMin(yAxis);
            double yMax = GetMax(yAxis);
            double zMin = GetMin(powerMap);
            double zMax = GetMax(powerMap);

            var mesh = new MeshGeometry3D();
            bool[,] valid = new bool[rows, cols];

            for (int r = 0; r < rows; r++)
            {
                for (int c = 0; c < cols; c++)
                {
                    double rawZ = powerMap[r, c];
                    bool isValid = !double.IsNaN(rawZ) && !double.IsInfinity(rawZ);
                    valid[r, c] = isValid;

                    // xAxis[c] = pulse, yAxis[r] = fast-time
                    double x = Normalize(xAxis[c], xMin, xMax, XNormMin, XNormMax);
                    double y = Normalize(yAxis[r], yMin, yMax, YNormMin, YNormMax);
                    double z = isValid ? Normalize(rawZ, zMin, zMax, ZNormMin, ZNormMax) : ZNormMin;

                    mesh.Positions.Add(new Point3D(x, y, z));

                    double u = cols == 1 ? 0.0 : (double)c / (cols - 1);
                    double v = rows == 1 ? 0.0 : 1.0 - (double)r / (rows - 1);
                    mesh.TextureCoordinates.Add(new Point(u, v));
                }
            }

            for (int r = 0; r < rows - 1; r++)
            {
                for (int c = 0; c < cols - 1; c++)
                {
                    if (!valid[r, c] || !valid[r, c + 1] || !valid[r + 1, c] || !valid[r + 1, c + 1])
                        continue;

                    int i00 = r * cols + c;
                    int i01 = r * cols + c + 1;
                    int i10 = (r + 1) * cols + c;
                    int i11 = (r + 1) * cols + c + 1;

                    mesh.TriangleIndices.Add(i00);
                    mesh.TriangleIndices.Add(i01);
                    mesh.TriangleIndices.Add(i11);
                    mesh.TriangleIndices.Add(i00);
                    mesh.TriangleIndices.Add(i11);
                    mesh.TriangleIndices.Add(i10);
                }
            }

            mesh.Normals = CalculateNormals(mesh);

            var brush = new ImageBrush(CreateColorMapBitmap(powerMap, zMin, zMax))
            {
                Stretch = Stretch.Fill,
                TileMode = TileMode.None
            };

            var material = new DiffuseMaterial(brush);
            var group = new Model3DGroup();
            group.Children.Add(new GeometryModel3D
            {
                Geometry = mesh,
                Material = material,
                BackMaterial = material
            });

            LogElapsed($"build colored surface {rows}x{cols}", stopwatch);
            return group;
        }

        private void AddDetectionPoints(
            double[] xAxis,
            double[] yAxis,
            double[,] powerMap,
            bool[,] detMask)
        {
            Stopwatch stopwatch = Stopwatch.StartNew();
            int rows = detMask.GetLength(0);
            int cols = detMask.GetLength(1);

            double xMin = GetMin(xAxis);
            double xMax = GetMax(xAxis);
            double yMin = GetMin(yAxis);
            double yMax = GetMax(yAxis);
            double zMin = GetMin(powerMap);
            double zMax = GetMax(powerMap);

            var points = new PointsVisual3D
            {
                Color = Colors.Red,
                Size = 6
            };

            int detectedCount = 0;
            for (int r = 0; r < rows; r++)
            {
                for (int c = 0; c < cols; c++)
                {
                    if (detMask[r, c])
                        detectedCount++;
                }
            }

            int step = 1;
            if (detectedCount > MaxRenderedDetectionPoints)
                step = (int)Math.Ceiling((double)detectedCount / MaxRenderedDetectionPoints);

            int detectionIndex = 0;
            for (int r = 0; r < rows; r++)
            {
                for (int c = 0; c < cols; c++)
                {
                    if (!detMask[r, c])
                        continue;

                    if (step > 1)
                    {
                        detectionIndex++;
                        if ((detectionIndex - 1) % step != 0)
                            continue;
                    }

                    double x = Normalize(xAxis[c], xMin, xMax, XNormMin, XNormMax);
                    double y = Normalize(yAxis[r], yMin, yMax, YNormMin, YNormMax);
                    double z = Normalize(powerMap[r, c], zMin, zMax, ZNormMin, ZNormMax);
                    points.Points.Add(new Point3D(x, y, z + 0.3));
                }
            }

            GraphViewport.Children.Add(points);
            LogElapsed($"add detection points {rows}x{cols} rendered={points.Points.Count} detected={detectedCount}", stopwatch);
        }

        private void AddAxes(double[] xAxis, double[] yAxis, double[,] powerMap)
        {
            Stopwatch stopwatch = Stopwatch.StartNew();

            double xMinData = GetMin(xAxis);
            double xMaxData = GetMax(xAxis);
            double xMidData = 0.5 * (xMinData + xMaxData);

            double yMinData = GetMin(yAxis);
            double yMaxData = GetMax(yAxis);
            double yMidData = 0.5 * (yMinData + yMaxData);

            double zMinData = GetMin(powerMap);
            double zMaxData = GetMax(powerMap);
            double zMidData = 0.5 * (zMinData + zMaxData);

            Point3D origin = new Point3D(XNormMin - 8, YNormMin - 8, ZNormMin);

            // X axis
            var xVisual = new LinesVisual3D { Color = Colors.Red, Thickness = 1.2 };
            xVisual.Points.Add(origin);
            xVisual.Points.Add(new Point3D(XNormMax, YNormMin - 8, ZNormMin));
            GraphViewport.Children.Add(xVisual);

            // Y axis
            var yVisual = new LinesVisual3D { Color = Colors.Green, Thickness = 1.2 };
            yVisual.Points.Add(origin);
            yVisual.Points.Add(new Point3D(XNormMin - 8, YNormMax, ZNormMin));
            GraphViewport.Children.Add(yVisual);

            // Z axis
            var zVisual = new LinesVisual3D { Color = Colors.DeepSkyBlue, Thickness = 1.2 };
            zVisual.Points.Add(origin);
            zVisual.Points.Add(new Point3D(XNormMin - 8, YNormMin - 8, ZNormMax));
            GraphViewport.Children.Add(zVisual);

            // ===== X ticks + labels =====
            AddTickX(XNormMin, $"{xMinData:0}");
            AddTickX((XNormMin + XNormMax) * 0.5, $"{xMidData:0}");
            AddTickX(XNormMax, $"{xMaxData:0}");

            // ===== Y ticks + labels =====
            AddTickY(YNormMin, $"{yMinData:0}");
            AddTickY((YNormMin + YNormMax) * 0.5, $"{yMidData:0}");
            AddTickY(YNormMax, $"{yMaxData:0}");

            // ===== Z ticks + labels =====
            AddTickZ(ZNormMin, $"{zMinData:0.0}");
            AddTickZ((ZNormMin + ZNormMax) * 0.5, $"{zMidData:0.0}");
            AddTickZ(ZNormMax, $"{zMaxData:0.0}");

            LogElapsed("add axes", stopwatch);
        }

        private void AddTickX(double x, string label)
        {
            var tick = new LinesVisual3D
            {
                Color = Colors.White,
                Thickness = 1.0
            };

            tick.Points.Add(new Point3D(x, YNormMin - 8, ZNormMin));
            tick.Points.Add(new Point3D(x, YNormMin - 5.5, ZNormMin));
            GraphViewport.Children.Add(tick);

            var text = new BillboardTextVisual3D
            {
                Position = new Point3D(x, YNormMin - 12, ZNormMin),
                Text = label,
                Foreground = Brushes.White
            };
            GraphViewport.Children.Add(text);
        }

        private void AddTickY(double y, string label)
        {
            var tick = new LinesVisual3D
            {
                Color = Colors.White,
                Thickness = 1.0
            };

            tick.Points.Add(new Point3D(XNormMin - 8, y, ZNormMin));
            tick.Points.Add(new Point3D(XNormMin - 5.5, y, ZNormMin));
            GraphViewport.Children.Add(tick);

            var text = new BillboardTextVisual3D
            {
                Position = new Point3D(XNormMin - 15, y, ZNormMin),
                Text = label,
                Foreground = Brushes.White
            };
            GraphViewport.Children.Add(text);
        }

        private void AddTickZ(double z, string label)
        {
            var tick = new LinesVisual3D
            {
                Color = Colors.White,
                Thickness = 1.0
            };

            tick.Points.Add(new Point3D(XNormMin - 8, YNormMin - 8, z));
            tick.Points.Add(new Point3D(XNormMin - 5.5, YNormMin - 8, z));
            GraphViewport.Children.Add(tick);

            var text = new BillboardTextVisual3D
            {
                Position = new Point3D(XNormMin - 18, YNormMin - 8, z),
                Text = label,
                Foreground = Brushes.White
            };
            GraphViewport.Children.Add(text);
        }

        private WriteableBitmap CreateColorMapBitmap(double[,] powerMap, double zMin, double zMax)
        {
            Stopwatch stopwatch = Stopwatch.StartNew();
            int rows = powerMap.GetLength(0);
            int cols = powerMap.GetLength(1);
            var bitmap = new WriteableBitmap(cols, rows, 96, 96, PixelFormats.Bgra32, null);
            int stride = cols * 4;
            byte[] pixels = new byte[rows * stride];

            for (int r = 0; r < rows; r++)
            {
                for (int c = 0; c < cols; c++)
                {
                    Color color = GetJetLikeColor(powerMap[r, c], zMin, zMax);

                    int rr = rows - 1 - r;
                    int index = rr * stride + c * 4;

                    pixels[index + 0] = color.B;
                    pixels[index + 1] = color.G;
                    pixels[index + 2] = color.R;
                    pixels[index + 3] = color.A;
                }
            }

            bitmap.WritePixels(new Int32Rect(0, 0, cols, rows), pixels, stride, 0);
            LogElapsed($"create color map bitmap {rows}x{cols}", stopwatch);
            return bitmap;
        }

        private Vector3DCollection CalculateNormals(MeshGeometry3D mesh)
        {
            Stopwatch stopwatch = Stopwatch.StartNew();
            var normals = new Vector3D[mesh.Positions.Count];

            for (int i = 0; i < mesh.TriangleIndices.Count; i += 3)
            {
                int i0 = mesh.TriangleIndices[i];
                int i1 = mesh.TriangleIndices[i + 1];
                int i2 = mesh.TriangleIndices[i + 2];

                Vector3D normal = Vector3D.CrossProduct(
                    mesh.Positions[i1] - mesh.Positions[i0],
                    mesh.Positions[i2] - mesh.Positions[i0]);

                if (normal.Length > 0)
                    normal.Normalize();

                normals[i0] += normal;
                normals[i1] += normal;
                normals[i2] += normal;
            }

            var result = new Vector3DCollection();
            foreach (Vector3D normal in normals)
            {
                Vector3D value = normal;
                if (value.Length > 0)
                    value.Normalize();
                else
                    value = new Vector3D(0, 0, 1);
                result.Add(value);
            }

            LogElapsed($"calculate normals triangles={mesh.TriangleIndices.Count / 3}", stopwatch);
            return result;
        }

        private double[,] ToDb(double[,] powerMap)
        {
            Stopwatch stopwatch = Stopwatch.StartNew();
            int rows = powerMap.GetLength(0);
            int cols = powerMap.GetLength(1);
            double[,] result = new double[rows, cols];

            for (int r = 0; r < rows; r++)
            {
                for (int c = 0; c < cols; c++)
                    result[r, c] = 10.0 * Math.Log10(powerMap[r, c] + 1e-12);
            }

            LogElapsed($"to dB {rows}x{cols}", stopwatch);
            return result;
        }

        private Color GetJetLikeColor(double value, double min, double max)
        {
            double t = Normalize(value, min, max, 0.0, 1.0);
            t = Math.Max(0.0, Math.Min(1.0, t));

            double r;
            double g;
            double b;

            if (t < 0.25)
            {
                r = 0;
                g = 4 * t;
                b = 1;
            }
            else if (t < 0.5)
            {
                r = 0;
                g = 1;
                b = 1 - 4 * (t - 0.25);
            }
            else if (t < 0.75)
            {
                r = 4 * (t - 0.5);
                g = 1;
                b = 0;
            }
            else
            {
                r = 1;
                g = 1 - 4 * (t - 0.75);
                b = 0;
            }

            return Color.FromRgb(
                (byte)(255 * Math.Max(0, Math.Min(1, r))),
                (byte)(255 * Math.Max(0, Math.Min(1, g))),
                (byte)(255 * Math.Max(0, Math.Min(1, b))));
        }

        private double Normalize(double value, double min, double max, double outMin, double outMax)
        {
            if (Math.Abs(max - min) < 1e-12)
                return (outMin + outMax) * 0.5;

            return outMin + (value - min) * (outMax - outMin) / (max - min);
        }

        // Python tofile + reshape(rows, cols) 와 동일한 해석
        // rows = fast-time, cols = pulse
        private double[,] ReadBinMatrixRaw(string path, int rows, int cols)
        {
            Stopwatch stopwatch = Stopwatch.StartNew();

            if (rows <= 0 || cols <= 0)
                throw new ArgumentException($"잘못된 행렬 크기: {rows}x{cols}");

            long expectedBytes = (long)rows * cols * sizeof(float);
            long actualBytes = new FileInfo(path).Length;

            if (actualBytes != expectedBytes)
                throw new InvalidOperationException(
                    $"파일 크기 불일치: expected={expectedBytes}, actual={actualBytes}, file={path}");

            double[,] data = new double[rows, cols];

            using (FileStream fs = new FileStream(path, FileMode.Open, FileAccess.Read, FileShare.ReadWrite))
            using (BinaryReader br = new BinaryReader(fs))
            {
                for (int r = 0; r < rows; r++)
                {
                    for (int c = 0; c < cols; c++)
                    {
                        data[r, c] = br.ReadSingle();
                    }
                }
            }

            LogElapsed($"read bin matrix raw {Path.GetFileName(path)} {rows}x{cols}", stopwatch);
            return data;
        }

        // Python: det_mask.astype(np.int32).tofile(...)
        private bool[,] ReadBinBoolMatrixRaw(string path, int rows, int cols)
        {
            Stopwatch stopwatch = Stopwatch.StartNew();

            if (rows <= 0 || cols <= 0)
                throw new ArgumentException($"잘못된 행렬 크기: {rows}x{cols}");

            long expectedBytes = (long)rows * cols * sizeof(int);
            long actualBytes = new FileInfo(path).Length;

            if (actualBytes != expectedBytes)
                throw new InvalidOperationException(
                    $"파일 크기 불일치: expected={expectedBytes}, actual={actualBytes}, file={path}");

            bool[,] data = new bool[rows, cols];

            using (FileStream fs = new FileStream(path, FileMode.Open, FileAccess.Read, FileShare.ReadWrite))
            using (BinaryReader br = new BinaryReader(fs))
            {
                for (int r = 0; r < rows; r++)
                {
                    for (int c = 0; c < cols; c++)
                    {
                        data[r, c] = br.ReadInt32() != 0;
                    }
                }
            }

            LogElapsed($"read bin bool matrix raw {Path.GetFileName(path)} {rows}x{cols}", stopwatch);
            return data;
        }

        private double GetMin(double[] data)
        {
            double min = double.MaxValue;
            foreach (double value in data)
            {
                if (value < min)
                    min = value;
            }
            return min;
        }

        private double GetMax(double[] data)
        {
            double max = double.MinValue;
            foreach (double value in data)
            {
                if (value > max)
                    max = value;
            }
            return max;
        }

        private double GetMin(double[,] data)
        {
            double min = double.MaxValue;
            int rows = data.GetLength(0);
            int cols = data.GetLength(1);

            for (int r = 0; r < rows; r++)
            {
                for (int c = 0; c < cols; c++)
                {
                    if (data[r, c] < min)
                        min = data[r, c];
                }
            }

            return min;
        }

        private double GetMax(double[,] data)
        {
            double max = double.MinValue;
            int rows = data.GetLength(0);
            int cols = data.GetLength(1);

            for (int r = 0; r < rows; r++)
            {
                for (int c = 0; c < cols; c++)
                {
                    if (data[r, c] > max)
                        max = data[r, c];
                }
            }

            return max;
        }

        private static void LogElapsed(string label, Stopwatch stopwatch)
        {
            string message = $"[AnalysisDwellGraphView] {label}: {stopwatch.ElapsedMilliseconds} ms";
            Console.WriteLine(message);
            Debug.WriteLine(message);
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

        private void GraphViewport_MouseDoubleClick(object sender, System.Windows.Input.MouseButtonEventArgs e)
        {
            AnalysisDashboardView parent = FindParent<AnalysisDashboardView>(this);
            if (parent == null)
                return;

            if (IsExpanded)
                parent.CloseExpandedRadar();
            else
                parent.ShowExpandedRadar(this);

            e.Handled = true;
        }

        private static void OnPanelTypeChanged(DependencyObject d, DependencyPropertyChangedEventArgs e)
        {
            AnalysisDwellGraphView view = d as AnalysisDwellGraphView;
            if (view == null)
                return;

            if (!view.IsLoaded)
                return;

            view.ConfigurePanel();
            view.LoadGraph();
        }

        private static void OnGraphInputChanged(DependencyObject d, DependencyPropertyChangedEventArgs e)
        {
            AnalysisDwellGraphView view = d as AnalysisDwellGraphView;
            if (view == null || !view.IsLoaded)
                return;

            view.LoadGraph();
        }

        private void ShowGraphUnavailable(string message)
        {
            GraphViewport.Children.Clear();
            GraphViewport.Children.Add(new DefaultLights());
            ToolTip = message;
            AxisInfoDimensionsText.Text = "FAST -- / PULSE --";
        }

        private void UpdateAxisInfo(int numFastTime, int numPulses)
        {
            AxisInfoDimensionsText.Text = $"FAST {numFastTime:000} / PULSE {numPulses:000}";
        }

        private void SetDefaultFitCamera()
        {
            double minX = XNormMin - 8.0;
            double maxX = XNormMax;

            double minY = YNormMin - 8.0;
            double maxY = YNormMax;

            double minZ = ZNormMin;
            double maxZ = ZNormMax;

            // 중심을 약간 아래로
            double zBias = 0.30;

            Point3D center = new Point3D(
                (minX + maxX) * 0.5,
                (minY + maxY) * 0.5,
                minZ + (maxZ - minZ) * zBias
            );

            // 더 위에서, 왼쪽 축면이 보이게
            Vector3D viewDir = new Vector3D(-1.0, 0.0, -90.0);
            viewDir.Normalize();

            double sizeX = maxX - minX;
            double sizeY = maxY - minY;
            double sizeZ = maxZ - minZ;

            double radius = 0.5 * Math.Sqrt(sizeX * sizeX + sizeY * sizeY + sizeZ * sizeZ);

            double fovDeg = 42.0;
            double fovRad = fovDeg * Math.PI / 180.0;

            double distance = radius / Math.Tan(fovRad * 0.5);

            // 조금 더 축소
            distance *= 1.55;

            Point3D position = center - viewDir * distance;

            GraphViewport.Camera = new PerspectiveCamera
            {
                Position = position,
                LookDirection = center - position,
                UpDirection = new Vector3D(0, 0, 1),
                FieldOfView = fovDeg
            };
        }
    }
}
