#include<bits/stdc++.h>
#include <stdlib.h>
#include <sys/types.h>
#include <sys/stat.h>
#include <fcntl.h>
#include <unistd.h>
#include <sys/wait.h>
#include <signal.h>

using namespace std;

#define INFNAME "dfa.txt"
int s,n;
int pc_fd[2];//file descriptor for state to coodinator communicaion
vector<array<int,2>> p;   //coordinator to state communication file descriptor
vector<bool> isfinal;
vector<vector<int>> delta;
volatile sig_atomic_t shutdown_requested = 0;

int term_stdin,term_stdout;

void redirect_input(int fd){dup2(fd,STDIN_FILENO);}
void redirect_output(int fd){dup2(fd,STDOUT_FILENO);}
void restoreIO(){dup2(term_stdin,STDIN_FILENO);dup2(term_stdout,STDOUT_FILENO);}


void state_process(int q)
{
    signal(SIGINT,SIG_IGN);
    close(pc_fd[0]); // child never reads from PC
    for(int i=0;i<n;i++){
        if(i==q){
            // don't write to own pipe
        } else {
            close(p[i][0]); // don't read other pipes
        }
    }
    redirect_input(p[q][0]);

    int s_my;
    bool final_state;

    cin>>s_my;
    cin>>final_state;

    vector<int> mydelta(s_my);
    for(int i=0;i<s_my;i++)
    {
        cin>>mydelta[i];
    }
    
    #ifdef _VERBOSE
        restoreIO();
        cout<<"+++ state "<<q<<" initialized. final= "<<final_state<<"\n";
    #endif

    while(true){ 
        redirect_input(p[q][0]);
        string cmd;
       
        cin>>cmd;
        if(cmd == "QUIT") {
            #ifdef _VERBOSE
    restoreIO();
    cout << "--- State " << q << " exiting gracefully ---\n";
    cout.flush();
            #endif
            cout<<"                                                +++ State"<<q<<" going to quit \n";
            cout.flush();
            exit(0);
        }
if(cmd != "TRANSITION")
        continue;
        
   cout.flush();

        redirect_output(pc_fd[1]);
        cout<<q<<endl;
        cout.flush();
        // Restore output for normal operations
        redirect_output(term_stdout);
    

        redirect_input(p[q][0]);
        char c;
        cin >> c;
        if(c=='#'){
            // Write state number to coordinator BEFORE printing ACCEPT/REJECT
            redirect_output(pc_fd[1]);
            cout << q << endl;
            cout.flush();
            
            restoreIO();
            if(final_state) cout<<"ACCEPT \n"<<endl;
            else cout<<"REJECT\n"<<endl;
            cout.flush();
            continue;
        }

        // INVALID SYMBOL
        if(c < 'a' || c >= 'a' + s_my) {
            restoreIO();
            cout << "INVALID INPUT SYMBOL: " << c << "\n";
            cout.flush();
            continue;
        }
        

       int next = mydelta[c - 'a'];

        restoreIO();
        cout << q << " -- " << c << " --> " << next << "\n";
        cout.flush();

        // Wake next state
        redirect_output(p[next][1]);
        cout << "TRANSITION" << endl;
        cout.flush();
        // Restore output
        redirect_output(term_stdout);
    }
}
void shutdown_handler(int sig)
{
    shutdown_requested = 1;   //flag set karo
}




int main(int argc,char* argv[])
{
   const char * filename=(argc>1)?argv[1]:"dfa.txt";
struct sigaction sa;
sa.sa_handler = shutdown_handler;
sigemptyset(&sa.sa_mask);
sa.sa_flags = 0;   // IMPORTANT: no SA_RESTART
sigaction(SIGINT, &sa, NULL);

   term_stdin=dup(STDIN_FILENO);
   term_stdout=dup(STDOUT_FILENO);

   int ifd=open(filename,O_RDONLY);
   if(ifd<0)
   {
    perror("error in opening dfa file");
    exit(1);
   }

   dup2(ifd,STDIN_FILENO);
   close(ifd);
   cin>>s;
   cin>>n;
   isfinal.resize(n);
   delta.assign(n,vector<int>(s));

   for(int i=0;i<n;i++)
   {
        int q;
        char type;
        cin>>q>>type;
        isfinal[i]=(type=='F');

        for(int j=0;j<s;j++)
        {
            cin>>delta[q][j];
        }
   }
   dup2(term_stdin,STDIN_FILENO);


    //initiate p central pipe
    pipe(pc_fd);


    p.resize(n);
    //making pipe for each state
    for(int i=0;i<n;i++)
    {
        pipe(p[i].data());//see
    }



    for(int i=0;i<n;i++)
    {
        pid_t pid=fork();
        if(pid==0)
        {
            cout<<"initiated child process"<<i<<endl;
            state_process(i);
            exit(0);
        }
        #ifdef _VERBOSE
        restoreIO();
        cout<<"+++ "<<(isfinal[i]?"FINAL":"NON-FINAL")<<" state "<<i<<" created "<<endl;
        #endif

    }
     close(pc_fd[1]); // coordinator doesn't write to PC
    for(int i=0;i<n;i++)
        close(p[i][0]); 

    #ifdef _VERBOSE
    restoreIO();
    cout<<"+++ Coordinator: "<<n<<" state processes are created \n";
    #endif

    sleep(1);

    for(int q=0;q<n;q++)
    {
        cout.flush();
        redirect_output(p[q][1]);
            

        cout<<s<<"\n";
        cout<<isfinal[q]<<"\n";
        for(int j=0;j<s;j++)
        {
            cout<<delta[q][j]<<" ";
        }
        cout<<"\n";
        cout.flush();

    }
    restoreIO();
    cout<<"+++ coordinator finished initialisation. states are waititng. \n";
    cout.flush();

    while(true) {
    string input;
    restoreIO();
    if (shutdown_requested) {
    cout << "\nCoordinator: Caught Ctrl+C. Shutting down states...\n";
    cout.flush();



    
    // Send QUIT to all states
    for(int i = 0; i < n; i++) {
        redirect_output(p[i][1]);
        cout<<"QUIT \n";
        cout.flush();
        restoreIO();
    }

    // Wait for all children
    for(int i = 0; i < n; i++) {
        wait(NULL);
    }

    cout << "Coordinator: All states terminated. Goodbye!\n";
    exit(0);
}


    cout<<"Enter string: ";
   
    cin>>input;

    if(shutdown_requested) continue;

if(cin.fail()) {
    cin.clear();   // clear error caused by signal
    continue;
}

    cout.flush();
    
    // Send TRANSITION to start state
    redirect_output(p[0][1]);
    cout<<"TRANSITION"<<endl;
    cout.flush();
    restoreIO();
    bool isdelimeter=false; 
    // Process each character
    for( auto c: input) {
        if (c == '#') {
            isdelimeter=true;
            break; 
        } 
        
        redirect_input(pc_fd[0]);
        int active_state;
        cin >> active_state;
        restoreIO();
        
        cout.flush();
        redirect_output(p[active_state][1]);
        cout << c << endl;
        cout.flush();
        restoreIO();
    }
    
    // Get final state after processing all characters
    redirect_input(pc_fd[0]);
    int active;
    cin >> active;
    restoreIO();
    
    // Send termination signal
    if(isdelimeter){
    redirect_output(p[active][1]);
    cout << '#' << endl;
    cout.flush();
    restoreIO();
    
    // Read the state number that will be sent when processing '#'
    redirect_input(pc_fd[0]);
    int final_state_read;
    cin >> final_state_read;  // This reads the state number sent by state process
    restoreIO();
    }
    else
    {
        cout<<"No string delimiter '#' is used so invalid input hence terminates invalidly"<<endl;
        exit(1);
    }
    cout<<"i am done processing the string "<<endl;
    cout.flush();
}

}