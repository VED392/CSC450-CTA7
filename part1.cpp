#include <iostream>
#include <thread>
#include <atomic>
#include <string>
#include <mutex>
#include <chrono>
#include <condition_variable>
#include <vector>
#include <sstream>
#include <exception>

//Global atomic couter for synchroniztiaon between threads
std::atomic<int> counter(0);

//Condition variable used to synchronize the threads
std::condition_variable cv;
std::mutex mtx; //Mutex to protect shareed buffer for counting
std::mutex print_mtx; // Mutex to avoid interleaved output while printing

// Shared buffer to collect all ouput form both threads
std::vector<std::string> allOutput;

// Funttion to format counting up messages
std::string formatCountingUp(int i) {
    return "Counting up: " + std::to_string(i);
}

// Funtion to format couting down messages
std::string formatCountingDown(int i) {
    return "Counting down: " + std::to_string(i);
}

//Function to simulate conting up to 20
void countUp(std::vector<std::string>& localOutput) {
    try {
        for (int i = 1; i <= 20; ++i) {
            //Simulate some work by sleeping for 100 milliseconds
            std::this_thread::sleep_for(std::chrono::milliseconds(100));
            //Update the atomic counter when reaching the last count(20)
            if (i == 20) {
                counter.store(i, std::memory_order_release);//Correct memory ordering for visibility
        }
        //add formatted output for this count to local buffer
        localOutput.push_back(formatCountingUp(i));
        }
        //Notify the counDown thread that counting is done by notifying the condition variable
        cv.notify_one();
    } catch (const std::exception& e) {
        std::cerr << "Exception in countUp thread: " << e.what() << std::endl;
    }
}

//Function to simulate counting down from 20 
void countDown(std::vector<std::string>& localOutput){
    try {
        std::unique_lock<std::mutex> lock(mtx);
        //Wait until countup thread finsishes (counter reaches 20), with timeout for safety
        if(!cv.wait_for(lock, std::chrono::seconds(5),[] () {
            return counter.load(std::memory_order_acquire) == 20;// Memory orderr ensures visibility of the update
        })) {
            std::cerr << "Timeout waiting for countUp to finish!" << std::endl;
            return;
        }

        //Start counting down after receiving signal from countUp thread
        for (int i = 20; i >= 1; --i){
            //Simulate work by sleeping for 100 milliseconds
            std::this_thread::sleep_for(std::chrono::milliseconds(100));
            //Add formatted output for this count to local buffer
            localOutput.push_back(formatCountingDown(i));
        }
        } catch (const std::exception& e){
            std::cerr << "Exception in countDown thread: " << e.what() << std::endl;
        }
    }
//Function to print all collected output from both threads
    void printOutput(){
        try{
            std::lock_guard<std::mutex> lock(print_mtx);//proctect the printing to avoid interleaved output
            for (const auto& line: allOutput){
                std::cout << line << std::endl;
            }
        } catch (const std::exception& e){
            std::cerr << "Exception in printOutput: " << e.what() << std::endl;
        }
    }

    int main(){
        try {
            //Check the initial counter state to ensure it's set to 0 
            if(counter.load() != 0){
                std::cerr << "ERROR: Initial counter state is not 0!" << std::endl;
                return 1;
            }

            //Prepare local buffers for both threads to store their ouput
            std::vector<std::string> outputUp, outputDown;

            //Create two threads: one for counting up, the other for counnting down
            std::thread t1(countUp, std::ref(outputUp));//Pass by reference to store results in local buffer
            std::thread t2(countDown, std::ref(outputDown));//Same here for countDown

            //Wait for both threads to finish execution before continuing
            if(t1.joinable()) t1.join();//Join the thread to ensure it finishes
            if(t2.joinable()) t2.join();//Same for the second thread

            //After both threads are done, merge their outputs into the shared buffer
        {
            std::lock_guard<std::mutex> lock(mtx);//Lock the mutex to protect shared buffer
            allOutput.insert(allOutput.end(), outputUp.begin(), outputUp.end());//Add countUp output
            allOutput.insert(allOutput.end(), outputDown.begin(), outputDown.end());//Add countDown output}
        }
        //Print the combined output after both thread have finished
        printOutput();
    } catch (const std::exception& e){
        std::cerr << "Exception in main: " << e.what() << std::endl;
        return 1;
    }
    return 0;
}
