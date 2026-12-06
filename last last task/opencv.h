#ifndef OPENCV_H
#define OPENCV_H
#include<opencv2/opencv.hpp>
#include<iostream>
#include<fstream>
#include<cmath>
#include<ctime>
using namespace std;
using namespace cv;
extern Mat frame;
extern int frame_id;
extern int sign;

extern vector<Vec3d>centers;
extern vector<Vec3d>centers1;
extern vector<Vec3d>centers2;
extern vector<Vec3d>centers3;

extern vector<Vec4d>centers_times;
extern vector<Vec2d>time_thetas;
extern vector<Point3f>objPoints;

extern Mat cameraMatrix;
extern Mat distCoeffs;

void operateframe(vector<vector<Point2f>>& points, int i, int j, vector<Point2f>& target_points, Point2f &plate_center);
int pushCenterBylevel(Vec3d& center, double time_s);
double reproject_error_dx(vector<Point2f>& target_points, vector<Point2f>& project_points);
Vec3d extimateCenter(vector<Vec3d>& p, Vec3d& C, Vec3d& a, double R);
Vec3d average_points(vector<Vec3d>& p);
void findCenter_axis(Vec3d &C, Vec3d &a);
void putText_plate_id(Vec3d& C, Vec3d& a,int flad_Ca, Vec3d& center, double time_s, string& plate_id);
void find_e(Vec3d C, Vec3d a, Vec3d centers, Vec3d &e);
void find_sign(Vec3d& C, Vec3d& a, Vec3d& e);
double find_omega(Vec3d &C, Vec3d &a,Vec3d &centers, Vec3d &e, double &time_s, double &theta);
string find_reason(bool pnp_valid, double reprojection_error_px, double t_z, Mat tvec, Mat rvec, string plate_id);
string find_state_status(string reason, int frame_id, double omega);
string csv(double a);
void find_alpha(double alpha, ofstream &fil);
#endif