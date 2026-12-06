#include"opencv.h"
Mat frame;
int frame_id = 0;
double h = 0.102, r=0.275;

int sign =1;

vector<Vec3d>centers;
vector<Vec3d>centers1;
vector<Vec3d>centers2;

vector<Vec3d>centers3;

vector<Vec4d>centers_times;
vector<Vec2d>time_thetas;
Mat cameraMatrix = (Mat_<double>(3, 3)
	<< 1781.053454, 0, 510.5751,
	0, 1781.686873, 472.9735,
	0, 0, 1);
Mat distCoeffs = (Mat_<double>(1, 5)
	<< -0.04420740074, -0.10815, -0.0006506219039, 0.0002, 0);
vector<Point3f>objPoints = {
	Point3f(-0.0675,-0.028,  0),
	Point3f(0.0675,-0.028, 0),
	Point3f(0.0675, 0.028, 0),
	Point3f(-0.0675, 0.028, 0)
};
void operateframe(vector<vector<Point2f>>& points, int i, int j, vector<Point2f>& target_points, Point2f &plate_center) {
	vector<Point2f>v;
	for (int n = 0;n < 4;n++) {
		v.push_back(points[i][n]);
		v.push_back(points[j][n]);
	}
	RotatedRect rect = minAreaRect(v);

	plate_center = rect.center ;
	target_points.resize(4);
	rect.points(target_points.data());

	if (target_points[0].y > target_points[2].y) {
		Point2f p = target_points[0];
		target_points.erase(target_points.begin());
		target_points.push_back(p);
	}//调序
	for (int k = 0;k < 4;k++) {
		line(frame, target_points[k], target_points[(k + 1) % 4], Scalar(255, 0, 0), 2);
		string s = to_string(k);
		putText(frame, s, target_points[k], FONT_HERSHEY_SIMPLEX, 0.6, Scalar(255, 0, 0));
	}
	return;
}
int flag1 = 1, flag2 = 0, flag3 =0 ;
int count_center = 1;
int pushCenterBylevel(Vec3d& center,double time_s) {
	if (centers3.size()==20){
		return 1;
		}

	if (!centers.empty() && fabs(centers.back()[1] - center[1]) >0.5*h) {
		if (count_center) {
			flag1 = 0;
			flag2 = 1;
			count_center = 0;
		}
		else {
			flag2 = 0;
			flag3 = 1;
		}
	}
	if (flag1)
		centers1.push_back(center);
	if (flag2)
		centers2.push_back(center);
	if (flag3)
		centers3.push_back(center);

	centers.push_back(center);
	centers_times.push_back({ center[0],center[1],center[2],time_s });

	if (centers3.size()==20) {
		double y1 = centers1[0][1];
		double y2 = centers2[0][1];
		double y3 = centers3[0][1];
		if ((y1 - y2) * (y1 - y3) < 0)
			centers = centers1;
		if ((y2 - y1) * (y2 - y3) < 0)
			centers = centers2;
		if ((y3 - y1) * (y3 - y2) < 0)
			centers = centers3;
	}
	return 0;
}
double reproject_error_dx(vector<Point2f>& target_points, vector<Point2f>& project_points) {
	double reprojection_error_px = 0;
	for (int n = 0;n < 4;n++) {
		double dx = target_points[n].x - project_points[n].x;
		double dy = target_points[n].y - project_points[n].y;
		reprojection_error_px += sqrt(dx * dx + dy * dy);
	}
	reprojection_error_px = reprojection_error_px / 4;
	return  reprojection_error_px;
}

Vec3d extimateCenter(vector<Vec3d>& p, Vec3d& C, Vec3d& a, double R) {
	Vec3d error(0, 0, 0);
	for (int i = 0;i < p.size();i++) {
		Vec3d r = p[i] - C;
		Vec3d radial = r - a * r.dot(a);
		double dist = norm(radial);
		if (dist < 1e-9)
			continue;
		error += radial / dist * (dist - R);
	}
	error /= (double)p.size();
	C += error * 0.8;

	return C;
}

Vec3d average_points(vector<Vec3d>& p) {
	Vec3d v(0, 0, 0);
	for (int m = 0;m < p.size();m++) {
		v += p[m];
	}
	v /= (double)p.size();
	return v;
}

void findCenter_axis(Vec3d& C, Vec3d& a) {
    C = average_points(centers);
	a = (centers[0] - C).cross(centers[1] - C);
	a /= norm(a);
	for (int n = 0;n < 100;n++) {
		C = extimateCenter(centers, C, a,r);
		a = (centers[1] - C).cross(centers[0] - C);
		a /= norm(a);
		if (a[1] < 0)
			a = -a;
	}
	cout << "C:" << C << "a:" << a << endl;
}
void find_e(Vec3d C, Vec3d a, Vec3d center, Vec3d& e) {
	if ((center - C).dot(a) < -0.051) {
		e = (center - C + sign*h * a) / norm(center - C +sign* h * a);
	}
	else if ((center - C).dot(a) > 0.051) {
		e = (center - C - sign*h * a) / norm(center - C - sign*h * a);
	}
	else
		e = (center - C) / norm(center - C);
}
void find_sign(Vec3d& C, Vec3d& a, Vec3d& e) {
	int n = centers_times.size();
	Vec3d e0 = a.cross(e);

	vector<Vec3d>p;
	for (int i = 0;i < n;i++) {
		p.push_back({ centers_times[i][0], centers_times[i][1] , centers_times[i][2] });
	}
	Vec2i signs(1, -1);
	Vec2d RMSE;


	for (int i = 0;i < 2;i++) {
		vector<double>thetas;
		for (auto center : p) {
			Vec3d R;
			if ((center - C).dot(a) < -0.051) {
				R= (center - C + signs[i] * h * a) / norm(center - C + signs[i] * h * a);
			}
			else if ((center - C).dot(a) > 0.051) {
				R= (center - C - signs[i] * h * a) / norm(center - C - signs[i] * h * a);
			}
			else
				R = (center - C) / norm(center - C);

			double theta = atan2(e0.dot(R), e.dot(R));
			if ((center - C).dot(a) < -0.051)
				theta = theta - signs[i] * CV_2PI / 3;
			else if ((center - C).dot(a) > 0.051)
				theta = theta + signs[i] * CV_2PI / 3;
			if (!thetas.empty())
			while (abs(thetas.back() - theta) > CV_PI)
				theta += CV_2PI;
			thetas.push_back(theta);
		}

		double sum_time = 0, sum_theta = 0, sum_time_time = 0, sum_time_theta = 0;
		
		for (int k = 0;k < n;k++) {
			double time = centers_times[k][3];
			double theta = thetas[k];
			sum_time += time;
			sum_theta += theta;
			sum_time_time += time * time;
			sum_time_theta += time * theta;
		}
		double w = (n * sum_time_theta - sum_time * sum_theta) / (n * sum_time_time - sum_time * sum_time);
		double theta0 = (sum_theta - w * sum_time) / n;
		double rmse = 0;
		for (int k = 0;k < n;k++) {
			double t = centers_times[k][3];
			Vec3d p_;
			if ((p[k] - C).dot(a) < -0.051)
			    p_ = C - a * h + r*(cos(w * t + signs[i] * CV_2PI / 3+ theta0) * e + sin(w * t + signs[i] * CV_2PI / 3+ theta0) * e0);
			else if ((p[k] - C).dot(a) > 0.051)
			    p_ = C + a * h + r*(cos(w * t - signs[i] * CV_2PI / 3+ theta0) * e + sin(w * t - signs[i ]* CV_2PI / 3+ theta0) * e0);
			else
			    p_ = C + r * (cos(w * t+ theta0) * e + sin(w * t+ theta0) * e0);
			rmse += norm(p[k] - p_) * norm(p[k] - p_);
		}
		rmse = sqrt(rmse / n);
		RMSE[i] = rmse;

	}
	if (RMSE[0] <= 0.9 * RMSE[1])
		sign = 1;
	if (RMSE[1] <= 0.9 * RMSE[0])
		sign = -1;
	cout << "RMSE"<<RMSE[0] << "  " << RMSE[1] << endl;
}


double find_omega(Vec3d& C, Vec3d& a, Vec3d& center, Vec3d& e, double& time_s, double &theta) {
	Vec3d e0 = a.cross(e);
	Vec3d R;
	find_e(C, a, center, R);
	theta = atan2(e0.dot(R), e.dot(R));
	if ((center - C).dot(a) < -0.051)
		theta = theta - sign*CV_2PI / 3;
	else if ((center - C).dot(a) > 0.051)
		theta = theta + sign*CV_2PI / 3;
	if (!time_thetas.empty())
		while(abs(time_thetas.back()[1] - theta) > CV_PI)
			theta += CV_2PI;

	time_thetas.push_back({ time_s,theta });
	while (time_s - time_thetas[0][0] > 2)
		time_thetas.erase(time_thetas.begin());
	if (time_s < 2)
    	return NAN;
	double sum_time = 0, sum_theta = 0, sum_time_time = 0, sum_time_theta = 0;
	int n = time_thetas.size();
	for (int i = 0;i < n;i++) {
		double time = time_thetas[i][0];
		double theta = time_thetas[i][1];
		sum_time += time;
		sum_theta += theta;
		sum_time_time += time * time;
		sum_time_theta += time * theta;
	}
	if ((n * sum_time_time - sum_time * sum_time) < 1e-9)
		return NAN;
	double omega = (n * sum_time_theta - sum_time * sum_theta) / (n * sum_time_time - sum_time * sum_time);
	cout << omega << endl;
	return omega;
}
void putText_plate_id(Vec3d& C, Vec3d& a, int flag_Ca, Vec3d& center, double time_s, string& plate_id) {
	if(flag_Ca)
		return;
	double p = (center - C).dot(a);

		if ((center - C).dot(a) < -0.051&& (center - C).dot(a) > -0.153)
			plate_id = "minus";
		else if ((center - C).dot(a) > 0.051&& (center - C).dot(a) <0.153)
			plate_id = "plus";
		else if((center - C).dot(a) >=-0.051&& (center - C).dot(a) <= 0.051)
			plate_id = "middle";
		else
			plate_id = "unknown";
		
	string time = "time:" + to_string(time_s) + "s";
	putText(frame, time, Point(100, 130), FONT_HERSHEY_SIMPLEX, 1, Scalar(0, 255, 0));
	putText(frame, plate_id, Point(100, 70), FONT_HERSHEY_SIMPLEX, 1, Scalar(0, 255, 0));
}
string find_reason(bool pnp_valid, double reprojection_error_px, double t_z, Mat tvec, Mat rvec, string plate_id) {
	string reason;
	if (!pnp_valid)
		reason = "solvePnP failed";
	else {
		if (reprojection_error_px > 0.5)
			reason = "reprojection_error_px over";
		if (t_z < 0)
			reason = "t_z";
		if (!(norm(tvec) < 1e10) ||!( norm(rvec) <1e10))
			reason = "tvec/rvec nan";
		if (plate_id == "unknown")
			reason = "plate_id:unknown";
	}
	return reason;
}
string find_state_status(string reason, int frame_id, double omega) {
	string state_status;
	if (frame_id >= 1200 && frame_id < 1260)
		state_status = "masked";
	else if(omega!=omega)
		state_status = "initializing";
	else if (reason.empty())
		state_status = "valid";
	else if (reason == "solvePnP failed"|| reason == "reprojection_error_px over"|| reason == "tvec/rvec nan"|| reason == "t_z"||reason == "no_pnp")
		state_status = "no_observation";
	else if (reason == "plate_id:unknown")
		state_status = "association_uncertain";
	return state_status;
}
void find_alpha(double alpha,ofstream &fil) {
	double error_150, obs_MAE1 = 0, fil_MAE1 = 0, obs_MAE2 = 0, fil_MAE2 = 0;
	double filtered_m;
	double reference_m = 2.5;
	double reaction_time = 0;
	int flag_first = 1;
	int n_count = 0;
	for (int n = 0;n <= 600;n++) {
		double t = n / 100.0;
		if (n >= 200)
			reference_m = 3.0;

		double observed_m = reference_m + 0.02 * sin(6 * CV_PI * t) + 0.01 * sin(34 * CV_PI * t);

		if (n == 150)
			observed_m += 0.4;

		if (n == 0)
			filtered_m = reference_m;
		else
			filtered_m = (1- alpha)* filtered_m + alpha * observed_m;

		if (n == 150)
			error_150 = abs(observed_m - reference_m) - abs(filtered_m - reference_m);

		if (n < 100) {
			obs_MAE1 += abs(observed_m - reference_m);
			fil_MAE1 += abs(filtered_m - reference_m);
		}

		if (n >= 300 && n < 400) {
			obs_MAE2 += abs(observed_m - reference_m);
			fil_MAE2 += abs(filtered_m - reference_m);
		}

		if (n >= 200 && flag_first) {
			if (abs(filtered_m - 3) <= 0.05)
				n_count++;
			else
				n_count = 0;
			if (n_count == 3) {
				reaction_time = (n - 202) / 100.0;
				flag_first = 0;
			}
		}
		fil << n << "," << t << "," << reference_m << "," << observed_m << "," << filtered_m << "\n";
	}
	fil << (obs_MAE1 - fil_MAE1) / 100.0 << "," << (obs_MAE2 - fil_MAE2) / 100.0 << "," << error_150 << "," << reaction_time << endl;
	cout << obs_MAE1 / 100 << fil_MAE1 / 100 << endl;
}
string csv(double a) {
	if (a != a)
		return " ";
	else
		return to_string(a);
}