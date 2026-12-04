#include <opencv2/opencv.hpp>

#include <iostream>
#include <cmath>

using namespace std;
using namespace cv;

constexpr double pi = 3.14159265358979323846;

constexpr int KEY_LEFT = 2424832;
constexpr int KEY_UP = 2490368;
constexpr int KEY_RIGHT = 2555904;
constexpr int KEY_DOWN = 2621440;

Matx33d to_opencv(
	1.0, 0.0, 0.0,
	0.0, -1.0, 0.0,
	0.0, 0.0, 1.0
);

struct MatTransform
{
	double cx;
	double cy;
	double ccx;
	double ccy;
	double tx = 0.0;
	double ty = 0.0;
	double theta = 0.0;
	double sx = 1.0;
	double sy = 1.0;
	double shx = 0.0;
	double shy = 0.0;
	double fx = 1.0;
	double fy = 1.0;
};

struct Slider
{
	int angle = 180; // -180..180 deg -> pos - 180
	int sx = 100;    // 0.10..3.00  -> pos / 100.0
	int sy = 100;    // 0.10..3.00  -> pos / 100.0
	int shx = 100;   // -1.00..1.00 -> (pos - 100) / 100.0
	int shy = 100;   // -1.00..1.00 -> (pos - 100) / 100.0
	int tx = 300;    // -300..300 px -> pos - 300
	int ty = 300;    // -300..300 px -> pos - 300
};

void apply_slider(MatTransform& data, const Slider& s)
{
	data.theta = (s.angle - 180) * CV_PI / 180.0;
	data.sx = std::max(0.1, s.sx / 100.0);
	data.sy = std::max(0.1, s.sy / 100.0);
	data.shx = (s.shx - 100) / 100.0;
	data.shy = (s.shy - 100) / 100.0;
	data.tx = s.tx - 300.0;
	data.ty = s.ty - 300.0;
}

void sync_sliders(const std::string& window_name, const MatTransform& t, Slider& s)
{
	s.angle = std::clamp(static_cast<int>(std::round(t.theta * 180.0 / pi)) + 180, 0, 360);
	s.sx = std::clamp(static_cast<int>(std::round(t.sx * 100.0)), 10, 300);
	s.sy = std::clamp(static_cast<int>(std::round(t.sy * 100.0)), 10, 300);
	s.shx = std::clamp(static_cast<int>(std::round(t.shx * 100.0)) + 100, 0, 200);
	s.shy = std::clamp(static_cast<int>(std::round(t.shy * 100.0)) + 100, 0, 200);
	s.tx = std::clamp(static_cast<int>(std::round(t.tx)) + 300, 0, 600);
	s.ty = std::clamp(static_cast<int>(std::round(t.ty)) + 300, 0, 600);

	cv::setTrackbarPos("Angle", window_name, s.angle);
	cv::setTrackbarPos("Scale X", window_name, s.sx);
	cv::setTrackbarPos("Scale Y", window_name, s.sy);
	cv::setTrackbarPos("Shear X", window_name, s.shx);
	cv::setTrackbarPos("Shear Y", window_name, s.shy);
	cv::setTrackbarPos("Tx", window_name, s.tx);
	cv::setTrackbarPos("Ty", window_name, s.ty);
}

Matx33d math_transform(const MatTransform& data)
{
	// Starting from here, I will write our matrix transformations

	Matx33d flip(
		data.fx, 0.0, 0.0,
		0.0, data.fy, 0.0,
		0.0, 0.0, 1.0
	);

	Matx33d scale(
		data.sx, 0.0, 0.0,
		0.0, data.sy, 0.0,
		0.0, 0.0, 1.0
	);

	Matx33d shear(
		1.0, data.shx, 0.0,
		data.shy, 1.0, 0.0,
		0.0, 0.0, 1.0
	);

	Matx33d rotate(
		cos(data.theta), -sin(data.theta), 0.0,
		sin(data.theta), cos(data.theta), 0.0,
		0.0, 0.0, 1.0
	);

	Matx33d translate(
		1.0, 0.0, data.tx,
		0.0, 1.0, data.ty,
		0.0, 0.0, 1.0
	);

	return translate * rotate * shear * flip * scale;
}

Matx33d make_transform(const MatTransform& data)
{
	Matx33d to_origin(
		1.0, 0.0, -data.cx,
		0.0, 1.0, -data.cy,
		0.0, 0.0, 1.0
	);

	Matx33d to_canvas(
		1.0, 0.0, data.ccx,
		0.0, 1.0, data.ccy,
		0.0, 0.0, 1.0
	);

	Matx33d mat_transform = math_transform(data);

	return to_canvas * to_opencv * mat_transform * to_opencv * to_origin;
}

void draw_arrows(Mat& canvas, const MatTransform& data, double axis_len = 50.0)
{
	MatTransform no_translation = data;
	no_translation.tx = 0;
	no_translation.ty = 0;

	Matx33d cv_trans = math_transform(no_translation);

	Vec3d i(1.0, 0.0, 0.0);
	Vec3d j(0.0, 1.0, 0.0);

	Vec3d i_cv = axis_len * (cv_trans * i);
	Vec3d j_cv = axis_len * (cv_trans * j);

	Point2d origin(data.ccx, data.ccy);
	Point2d i_tip(data.ccx + i_cv(0), data.ccy - i_cv(1));
	Point2d j_tip(data.ccx + j_cv(0), data.ccy - j_cv(1));

	cv::arrowedLine(canvas, origin, i_tip, Scalar(0, 0, 255), 3, LINE_AA, 0, 0.2);
	cv::arrowedLine(canvas, origin, j_tip, Scalar(0, 255, 0), 3, LINE_AA, 0, 0.2);
}

int main()
{
	double width = 1400.0;
	double height = 1000.0;
	double theta = pi / 6.0;

	MatTransform mat_transform = { 0.0, 0.0, width / 2.0, height / 2.0};

	string main_window = "Image Window";
	string win = "Sliders Window";
	Mat output;
	Slider slider;

	string image_path = samples::findFile("images/battal.png");
	Mat img = imread(image_path, cv::IMREAD_COLOR);

	if (img.empty())
	{
		cout << "Could not read the image: " << image_path << endl;
		return 1;
	}

	mat_transform.cx = img.cols / 2.0;
	mat_transform.cy = img.rows / 2.0;

	Mat mat2x3 = Mat(make_transform(mat_transform))(Rect(0, 0, 3, 2));
	warpAffine(img, output, mat2x3, Size(width, height), INTER_LINEAR, BORDER_CONSTANT, Scalar(18, 18, 22));

	draw_arrows(output, mat_transform);

	imshow(main_window, output);

	cv::namedWindow(win, cv::WINDOW_AUTOSIZE);
	cv::createTrackbar("Angle", win, &slider.angle, 360);
	cv::createTrackbar("Scale X", win, &slider.sx, 300);
	cv::createTrackbar("Scale Y", win, &slider.sy, 300);
	cv::createTrackbar("Shear X", win, &slider.shx, 200);
	cv::createTrackbar("Shear Y", win, &slider.shy, 200);
	cv::createTrackbar("Tx", win, &slider.tx, 600);
	cv::createTrackbar("Ty", win, &slider.ty, 600);

	int k;
	while (k = waitKeyEx(15))
	{
		if (k == 27 || k == 'q')
			break;

		switch (k)
		{
		case '0':
		case ' ':
			mat_transform.tx = 0.0;
			mat_transform.ty = 0.0;
			mat_transform.theta = 0.0;
			mat_transform.sx = 1.0;
			mat_transform.sy = 1.0;
			mat_transform.shx = 0.0;
			mat_transform.shy = 0.0;
			mat_transform.fx = 1.0;
			mat_transform.fy = 1.0;

			sync_sliders(win, mat_transform, slider);
			break;
		case 'r':
			mat_transform.theta += theta;
			sync_sliders(win, mat_transform, slider);
			break;
		case 'R':
			mat_transform.theta -= theta;
			sync_sliders(win, mat_transform, slider);
			break;
		case 's':
			mat_transform.sx += 1.0;
			mat_transform.sy += 1.0;
			sync_sliders(win, mat_transform, slider);
			break;
		case 'S':
			mat_transform.sx -= 1.0;
			mat_transform.sy -= 1.0;
			sync_sliders(win, mat_transform, slider);
			break;
		case 'h':
			mat_transform.shx += 1.0;
			sync_sliders(win, mat_transform, slider);
			break;
		case 'H':
			mat_transform.shx -= 1.0;
			sync_sliders(win, mat_transform, slider);
			break;
		case 'y':
			mat_transform.shy += 1.0;
			sync_sliders(win, mat_transform, slider);
			break;
		case 'Y':
			mat_transform.shy -= 1.0;
			sync_sliders(win, mat_transform, slider);
			break;
		case KEY_RIGHT:
			mat_transform.tx += 5;
			sync_sliders(win, mat_transform, slider);
			break;
		case KEY_LEFT:
			mat_transform.tx -= 5;
			sync_sliders(win, mat_transform, slider);
			break;
		case KEY_UP:
			mat_transform.ty += 5;
			sync_sliders(win, mat_transform, slider);
			break;
		case KEY_DOWN:
			mat_transform.ty -= 5;
			sync_sliders(win, mat_transform, slider);
			break;
		}

		apply_slider(mat_transform, slider);

		Mat mat2x3 = Mat(make_transform(mat_transform))(Rect(0, 0, 3, 2));
		warpAffine(img, output, mat2x3, Size(width, height), INTER_LINEAR, BORDER_CONSTANT, Scalar(18, 18, 22));
		draw_arrows(output, mat_transform);

		imshow(main_window, output);
	}

	return 0;
}