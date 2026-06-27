#include <bits/stdc++.h>
#include <unistd.h>
#include <sys/types.h>
#include <sys/wait.h>
#include <signal.h>
using namespace std;
unordered_map<int,int> customer_process;
int t,n;
queue<int> q;
volatile sig_atomic_t customer_left = 0;
volatile sig_atomic_t got_request = 0;

void usr2_handler(int sig)
{
    customer_left = 1;   // DO NOT enqueue
}



void usr1_handler(int sig)
{
    got_request = 1;

    int customer_id, r;
    ifstream fin("request.txt");
    fin >> customer_id >> r;
    fin.close();

    cout << "Agent: Customer " << customer_id
         << " requested " << r << " tickets\n";

    pid_t cust_pid = customer_process[customer_id];

    if (r <= t) {
        t -= r;
        cout << "Agent: Booking successful, remaining tickets " << t << "\n";
        kill(cust_pid, SIGUSR1);
    } else {
        cout << "Agent: Booking failed, only " << t << " tickets left\n";
        kill(cust_pid, SIGUSR2);
    }
}
void print_queue(queue<int> q) {
    cout << "Agent: Queue = ( ";
    while (!q.empty()) {
        cout << q.front() << " ";
        q.pop();
    }
    cout << ") Available = " << t << endl;
}

int main(int argc, char *argv[])
{
    // read t and n from command line
    t = stoi(argv[1]);
    n = stoi(argv[2]);

    // seed randomness (agent process)
    srand(getpid());

    // create array 1..n
    vector<int> arr(n);
    for (int i = 0; i < n; i++) {
        arr[i] = i + 1;
    }

    //  shuffle vector entry randomly
    for (int i = n - 1; i >= 1; i--) {
        int j = rand() % (i + 1);   // 0 <= j <= i
        swap(arr[i], arr[j]);
    }

    // now push arr ordering into queue
    
    for (int i = 0; i < n; i++) {
        q.push(arr[i]);
        cout<<"customer "<<i+1<<" joins the booking sytem"<<endl;
    }
int top_customer,child_pid;
    for(int i=0;i<n;i++)
    {
        top_customer=arr[i];
        
        child_pid=fork();
        if(child_pid==0)
        {
           // cout<<"agent: i have initiated "<<top_customer<<" child process"<<endl;
            string id = to_string(top_customer);
            execl("./customer", "customer", id.c_str(), (char*)NULL);
            perror("execl failed");
            exit(1);
        }
        else
        {
            
            customer_process[top_customer]=child_pid;
        }
    }
    sleep(1);
    signal(SIGUSR2,usr2_handler);
    signal(SIGUSR1,usr1_handler);
    while(!q.empty())
    {
        if(t==0)
        {
            // terminate all remaining customers
            while(!q.empty()) {
                int cid = q.front(); q.pop();
                kill(customer_process[cid], SIGKILL);
            }
            
            break;
        }
        sleep(1);
        print_queue(q);
        top_customer=q.front();
        q.pop();
       customer_left = 0;
got_request = 0;

kill(customer_process[top_customer], SIGUSR1);

while (!customer_left && !got_request)
    pause();

if (!customer_left)
    q.push(top_customer);

    }
    if(t==0)
    cout<<"Agent: Booking session over (no more tickets available)"<<endl;
    else
    cout<<"Agent: Booking session over (no more customers available)"<<endl;
    exit(0);
    return 0;
}
