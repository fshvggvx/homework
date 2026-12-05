#include"opencv.h"
int main() {

	VideoCapture cap("../../../../video/outpost.avi");
	if (!cap.isOpened()) {
		cout << "视频无法打开" << endl;
		return -1;
	}

	int fourcc=VideoWriter::fourcc('m', 'p', '4', 'v');
	double fps = cap.get(CAP_PROP_FPS);
	Size sz(cap.get(CAP_PROP_FRAME_WIDTH), cap.get(CAP_PROP_FRAME_HEIGHT));
	VideoWriter writer("../../../../output/result.avi",fourcc,fps,sz);

	if (!writer.isOpened()) {
		cout << "视频无法写入" << endl;
		return -1;
	}

	ofstream obs("../../../../output/observations.csv");
	ofstream sta("../../../../output/states.csv");
	ofstream fil("../../../../output/filter_test.csv");
	obs <<  setprecision(6)
	    << "frame_id,time_s,candidate_id,"
		"corner0_u_px,corner0_v_px,corner1_u_px,corner1_v_px,"
		"corner2_u_px,corner2_v_px,corner3_u_px,corner3_v_px,"
		"center_u_px,center_v_px,plate_id,pnp_valid,"
		"tvec_x_m,tvec_y_m,tvec_z_m,reprojection_error_px,"
		"used_for_state,used_for_distance,"
		"distance_raw_m,distance_filtered_m,reason\n";
	
	sta << "frame_id,time_s,state_status,segment_id,primary_plate_id,"
		 "rotation_center_x_m,rotation_center_y_m,rotation_center_z_m,"
		 "axis_x,axis_y,axis_z,theta_rad,omega_rad_s\n";

	fil << "n,time_s,reference_m,observed_m,filtered_m\n";
	double alpha = 0.15;
    find_alpha(alpha, fil);

	Vec3d C(NAN, NAN, NAN), a(NAN, NAN, NAN), e;
	int flag_Ca = 1;
	int flag_e = 1;
	int flag_distant = 1;
	double distance_filter_m;
	double distance_record;
	int segment_id = 1;
	double time_record=0;
	while (cap.read(frame)) {//
		frame_id++;
		double time_s = frame_id / fps;
		Mat hsv,hsv_mask, rvec, tvec,tvec_;
		Vec3d center(0,0,0);
		int candidate_id = 0;
		int find_candidate_id = 0;
		bool pnp_valid = 0;
		Point2f plate_center;
		string plate_id = "";
		double t_x, t_y, t_z;
		double reprojection_error_px;
		double distance_raw_m;
		bool used_for_distance = 0;
		bool used_for_state = 0;
		string reason ;
		string state_status;
		double theta = NAN, omega = NAN;


		cvtColor(frame, hsv, COLOR_BGR2HSV);
		medianBlur(hsv, hsv, 3);
		inRange(hsv, Scalar(0,102,134), Scalar(33,255,255), hsv_mask);

		vector<vector<Point>>contours;
		vector<vector<Point2f>>points;
		vector<Point2f> target_points;
		vector<Point2f>project_points;
		
		findContours(hsv_mask, contours, RETR_EXTERNAL, CHAIN_APPROX_SIMPLE);
	
			for (int i = 0;i < contours.size();i++) {
				Rect roi = boundingRect(contours[i]);
				if (roi.height / roi.width > 1&& roi.height * roi.width > 50) {
					rectangle(frame, roi, Scalar(0, 0, 255));
				Point2f p0( roi.x, roi.y );
				Point2f p1( roi.x + roi.width, roi.y );
				Point2f p2( roi.x + roi.width, roi.y + roi.height );
				Point2f p3( roi.x, roi.y + roi.height );
					 points.push_back({ p0,p1,p2,p3 });
				}
			}

			for (int i = 0;i < points.size();i++) 
				for (int j = i + 1;j < points.size();j++) {
					double dy = abs(points[i][0].y - points[j][0].y);

					if (dy < 20 && (frame_id < 1200 || frame_id >= 1260)) {
						candidate_id++;
						operateframe(points, i, j, target_points, plate_center);
						pnp_valid = solvePnP(objPoints, target_points, cameraMatrix, distCoeffs, rvec, tvec);

						if (pnp_valid) {
							projectPoints(objPoints, rvec, tvec, cameraMatrix, distCoeffs, project_points);
							reprojection_error_px = reproject_error_dx(target_points, project_points);
							center = (Vec3d)tvec;
							t_x = center[0];
							t_y = center[1];
							t_z = center[2];

							putText_plate_id(C, a, flag_Ca, center, time_s, plate_id);
							reason = find_reason(pnp_valid, reprojection_error_px, t_z, tvec, rvec, plate_id);
							if (reason.empty()) {
								used_for_state = 1;
								used_for_distance = 1;
							}

							if (flag_Ca && used_for_state && pushCenterBylevel(center, time_s)) {
								findCenter_axis(C, a);
								flag_Ca = 0;
							}

							if (!flag_Ca && used_for_state) {
								if (flag_e) {
									find_e(C, a, center, e);
									find_sign(C, a, e);
									find_e(C, a, center, e);
									flag_e = 0;
								}
								omega = find_omega(C, a, center, e, time_s, theta);
							}

							if (used_for_distance) {
								distance_raw_m = norm(tvec);
								distance_record = distance_raw_m;

								if (flag_distant) {
									distance_filter_m = distance_raw_m;
									flag_distant = 0;
								}
								else
									distance_filter_m = distance_filter_m * (1 - alpha) + distance_raw_m * alpha;
							}

							if (used_for_state) {
								if (time_record == 0)
									time_record = time_s;
								if ((time_s - time_record)* omega >CV_PI)
									segment_id++;
								time_record = time_s;
							}

							string distance = "distance:" + to_string(distance_raw_m) + "m";
							putText(frame, distance, Point(100, 100), FONT_HERSHEY_SIMPLEX, 1, Scalar(0, 255, 0));
						}


						obs << frame_id << "," << time_s << "," << candidate_id << ","
							<< target_points[0].x << "," << target_points[0].y << ","
							<< target_points[1].x << "," << target_points[1].y << ","
							<< target_points[2].x << "," << target_points[2].y << ","
							<< target_points[3].x << "," << target_points[3].y << ","
							<< plate_center.x << "," << plate_center.y << ","
							<< plate_id << "," << (int)pnp_valid << ",";

						if (pnp_valid)
							obs << t_x << "," << t_y << "," << t_z << ","
							<< reprojection_error_px << ","
							<< (int)used_for_state << "," << (int)used_for_distance << ","
							<< distance_raw_m << "," << distance_filter_m << ",";
						else
							obs << " " << "," << " " << "," << " " << ","
							<< " " << ","
							<< " " << "," << " " << ","
							<< " " << "," << " " << ",";

						obs << reason + "\n";
					}
					
				}

			state_status = find_state_status(reason, frame_id,omega);
			sta << frame_id << "," << time_s << "," << state_status << "," << segment_id << ","
				<< plate_id << ",";
			if (state_status != "valid")
				sta << " " << "," << " " << "," << " " << "," << " " << "," << " " << "," << " " << "," << " " << "," << " " << "\n";
			else
			sta<< csv(C[0]) << "," << csv(C[1]) << "," <<csv( C[2]) << ","
				<< csv(a[0]) << "," << csv(a[1]) << "," <<csv(a[2]) << "," << csv(theta) << "," <<csv(omega) << "\n";
			 
			imshow("1", frame);
			writer.write(frame);
			waitKey(16);

	}

	obs.close();
	sta.close();
	fil.close();
	cap.release();
	writer.release();
}
