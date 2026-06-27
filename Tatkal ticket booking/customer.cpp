#include <bits/stdc++.h>
#include <unistd.h>
#include <sys/types.h>
#include <sys/wait.h>
#include <signal.h>
using namespace std;
int times_applied;
int parent_pid;
int customer_id;
int want_to_buy;
int seats;
int start=0;
volatile sig_atomic_t waiting_for_result = 0;

void usr2_handler(int sig)
{
    cout << "customer: " << customer_id
         << " booking " << times_applied << " failed\n";
    waiting_for_result = 0;
}

void usr1_handler(int sig)
{
    /* CASE 1: booking result */
    if (waiting_for_result) {
        cout << "customer: " << customer_id
             << " booking " << times_applied << " successful\n";
        waiting_for_result = 0;
        return;
    }

    /* CASE 2: agent says: your turn */
    if (times_applied == 2) {
        kill(parent_pid, SIGUSR2);
        cout << "customer " << customer_id
             << " leaving after 2 successful bookings\n";
        exit(0);
    }

    want_to_buy = rand() % 2;
    if (want_to_buy == 0) {
        kill(parent_pid, SIGUSR2);
        cout << "customer " << customer_id
             << " leaving (not willing to buy second ticket)\n";
        exit(0);
    }

    seats = 1 + rand() % 4;
    times_applied++;

    ofstream fout("request.txt");
    fout << customer_id << " " << seats << endl;
    fout.close();

    waiting_for_result = 1;      // 🔴 IMPORTANT
    kill(parent_pid, SIGUSR1);   // send request
}


int main(int argc,char* argv[])
{
   times_applied=0;
   parent_pid=getppid();
   customer_id=atoi(argv[1]);
    signal(SIGUSR1,usr1_handler);
   signal(SIGUSR2,usr2_handler);
    

    while(1) pause();

}