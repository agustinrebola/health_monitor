/*
This file describes how the steps are calculated.
First the stride is found by comparing the last 3 seconds of arm 
movement with the previous 3 seconds of arm movement, but shifted 
back in time by the stride. The correlation is a number between -1 and 1 
that tells us if the arm movements repeat or if they are out of phase. 
The stride is the lag that makes the arm movement repeat best.
Once the stride is found, the steps are calculated as 
2 * 100 samples/s * 60 s / lag, and added to the total count 
if the arm movement is confirmed to be walking: the movement 
repeats, the wrist is swinging and the stride is steady.
The parameters that control the step counting can be 
changed until the step counting is accurate for the user
*/

#include "Steps.h"                
#include <math.h>                 

//to allow for quick calibration, these parameters can be changed iuntil
//the step counting is accurate for the user.
//these parameters are currently the most accurates
int WINDOW 			= 300;                 	//comparing window size in samples at 100Hz
int MIN_LAG 		= 80;                  	//shortest stride recorded
int MAX_LAG 		= 220;                 	//longest stride recorded
int SCAN_EVERY 		= 100;                	//search for the stride once per second
float DOUBLE_MARGIN = 0.1f;          		//a lag twice as long that scores nearly as well is the real stride

//parameters to distinguish arm swing from other movements
float MIN_CORRELATION 	= 0.15f;       		//how well the arm movement must repeat
float MIN_ROTATION_DPS 	= 25.0f;      		//walking swings the wrist, taps on a table barely turn it (10-17)
float LAG_TOLERANCE 	= 0.15f;         	//two searches agree if their strides are within 15%
int MAX_HELD_SECONDS 	= 3;            	//steps of uncertain seconds are kept this long, waiting for walking to be confirmed

//sets everything to its starting point values
Steps::Steps() {
  reset();
}

//sets all values to 0 
void Steps::reset() {

	//clear the stored acceleration
	for(int i = 0; i < HISTORY; i++) {
		ax_history[i] = 0;
		ay_history[i] = 0;
		az_history[i] = 0;
	}
	history_write_index = 0;
	history_sample_count = 0;

	//clear the variables used to decide if the arm is swinging 
	samples_since_scan = 0;
	rotation_sum = 0;
	last_lag = 0;
	steps_not_added = 0;
	failed_steps = 0;
	held_seconds = 0;

	//clear the results
	count = 0;
	walking = false;
	cadence = 0;
}

/*
Caulcuate correlation between the 2 movement windows and
determine if both movements were similar or not.
*/
float Steps::correlation(int lag){
	float* axes[3] = {ax_history, ay_history, az_history};
	//sums used to calculate the correlation, added up over the three axes
	float sum_xy = 0;
	float sum_xx = 0;
	float sum_yy = 0;
	for(int axis = 0; axis < 3; axis++){
		float* history = axes[axis];
		//add all samples for both the previous window and the curretn widnow
		float newer_sum = 0;								//keep track of total acceleration in the current window
		float older_sum = 0;								//keep track of total acceleration in the previous window, lag samples back
		for (int i = 0; i < WINDOW; i++){					//add all values in buffer from newest value to oldest , wrapping around if possible.
			int newer_index = history_write_index - 1 - i;	
			if(newer_index < 0){							//the history if circular, so wrap around to the end if the index is negative
				newer_index = newer_index + HISTORY;		
			}
			int older_index = newer_index - lag;
			if(older_index < 0){
				older_index = older_index + HISTORY;
			}
			newer_sum = newer_sum + history[newer_index];	//total sum of the current window
			older_sum = older_sum + history[older_index];	//total sum of the previous window
		}
		float newer_mean = newer_sum / WINDOW;				//average acceleration in the current window
		float older_mean = older_sum / WINDOW;				//average acceleration in the previous window

		//subtract the mean from each sample and add up the products and squares to calculate the correlation
		for(int i = 0; i < WINDOW; i++){
			int newer_index = history_write_index - 1 - i;
			if(newer_index < 0){
				newer_index = newer_index + HISTORY;
			}
			int older_index = newer_index - lag;
			if(older_index < 0){
				older_index = older_index + HISTORY;
			}
			float newer = history[newer_index] - newer_mean;
			float older = history[older_index] - older_mean;
			sum_xy = sum_xy + newer * older;					//stores total sum of the products of the two windows
			sum_xx = sum_xx + newer * newer;					//stores total sum of the squares of the current window
			sum_yy = sum_yy + older * older;					//stores total sum of the squares of the previous window
		}
	}

	//if no movement was detected, the correlation is zero
	if(sum_xx <= 0 || sum_yy <= 0){
		return 0;
	}
	//correlation formula: sum of the products divided by the product of the sums of squares, result is between -1 and 1
	return sum_xy / sqrtf(sum_xx * sum_yy);
}

/*
Process one sample of IMU
*/
void Steps::update(float ax,
                   float ay,
                   float az,
                   float gx,
                   float gy,
                   float gz){

	//save the acceleration measurements in the history, if reaching the end of the buffer wrap around to the start
	ax_history[history_write_index] = ax;
	ay_history[history_write_index] = ay;
	az_history[history_write_index] = az;
	history_write_index = (history_write_index + 1) % HISTORY;
	if(history_sample_count < HISTORY){
		history_sample_count = history_sample_count + 1;
	}

	//get wrist rotation speed
	//and increase sample count since last time stride calculated
	rotation_sum = rotation_sum + sqrtf(gx * gx + gy * gy + gz * gz);
	samples_since_scan = samples_since_scan + 1;

	//if a second hasn't passed sine the last stride caulculation,
	//return to main loop
	if(samples_since_scan < SCAN_EVERY){
		return;
	}
	const float rotation_average = rotation_sum / samples_since_scan;
	samples_since_scan = 0;
	rotation_sum = 0;
	if(history_sample_count < HISTORY){
		return;
	}

	//find best stride value for the current window of movements
	float best_correlation = -1;
	int lag = 0;
	for(int candidate_lag = MIN_LAG; candidate_lag <= MAX_LAG; candidate_lag++){
		const float score = correlation(candidate_lag);
		if(score > best_correlation){
		best_correlation = score;
		lag = candidate_lag;
		}
	}

	//sometimes the stride is twice as long as the one found, 
	//if it scores nearly as well use that instead
	if(lag * 2 <= MAX_LAG){
		float double_correlation = correlation(lag * 2);
		if(double_correlation >= best_correlation - DOUBLE_MARGIN){
			lag = lag * 2;
			best_correlation = double_correlation;
		}
	}

	//if last stride and this stride are close enough, they agree
	bool stride_agrees = last_lag != 0 && fabsf((float)(lag - last_lag)) <= LAG_TOLERANCE * last_lag;
	last_lag = lag;                 	//stores the stride for the next search

	//walking: the movement repeats, the wrist is swinging and the stride is steady
	walking = best_correlation >= MIN_CORRELATION && rotation_average >= MIN_ROTATION_DPS && stride_agrees;

	//if this second is not walking, no steps are added now
	if(walking == false){
		cadence = 0;

		//the wrist is swinging but the rhythm was not clear: hold this second's steps,
		//they are added if walking is confirmed within 3 s, a single uneven step should not lose them
		if(rotation_average >= MIN_ROTATION_DPS && held_seconds < MAX_HELD_SECONDS){
			failed_steps = failed_steps + 200.0f / lag;
			held_seconds = held_seconds + 1;
		}else{
			failed_steps = 0;                                //no swinging, or held too long: it was not walking
			held_seconds = 0;
		}
		return;
	}

	//two steps per stride: steps per minute = 2 * 100 samples/s * 60 s / lag
	cadence = 12000.0f / lag;

	//add the steps of this second and of the held seconds, keeping the part below one step for the next second
	steps_not_added = steps_not_added + 200.0f / lag + failed_steps;
	failed_steps = 0;
	held_seconds = 0;
	while(steps_not_added >= 1.0f){
		count = count + 1;
		steps_not_added = steps_not_added - 1.0f;
	}
}
