#include <bits/stdc++.h>
#include <unistd.h>
#include <sys/wait.h>

using namespace std;

const int MAXN = 20;

int n;
int adj[MAXN + 1][MAXN + 1];

// function to read a graph
void read_graph() {
    ifstream fin("graph.txt");
    if (!fin) {
        perror("graph.txt");
        exit(1);
    }

    fin >> n;
    memset(adj, 0, sizeof(adj));

    int u;
    string arrow;
    string line;

    while (fin >> u >> arrow) {
        getline(fin, line);
        stringstream ss(line);
        int v;
        while (ss >> v) {
            adj[u][v] = 1;   // its an directed graph
        }
    }
    fin.close();
}

//function to know if v node already exist in path or not 
bool visited(int argc, char *argv[], int v) {
    for (int i = 1; i < argc; i++)
        if (stoi(argv[i]) == v)
            return true;
    return false;
}

int main(int argc, char *argv[]) {
    read_graph();

    // print PID and current path
    cout << "*** Process " << getpid() << ":";
    for (int i = 1; i < argc; i++)
        cout << " " << argv[i];
    cout << endl;
//c keeps track of current ham_cycle_path length 
    int c = argc - 1;

    // c == n base process
    if (c == n) {
        int first = stoi(argv[1]);
        int last  = stoi(argv[n]);
//this is base case condition where we check till now path length is n and then start and end should be adjacent of each other 
        if (adj[last][first]) {//if condition satisfied then hamiltonian cycle exist so print it 
            cout << "Hamiltonian cycle found:";
            for (int i = 1; i <= n; i++)
                cout << " " << argv[i];
            cout << " " << first << endl;//to show cycle
            exit(0);   
        }
        exit(1);       
    }

    // c == 0 start process
    if (c == 0) {
        pid_t pid = fork();//new process created
        if (pid == 0) {
            char *newargv[3];
            newargv[0] = argv[0];
            newargv[1] = (char *)"1";//as start assumed 1 to be start node 
            newargv[2] = NULL;
            execv(argv[0], newargv);
            //if exec fails then this is executed and return 1
            perror("exec");
            exit(1);
        } else {
            int status;
            waitpid(pid, &status, 0); 

            if (WEXITSTATUS(status) == 0)
                exit(0);
//if this child return 1 it means no hamiltonian cycle found 
            cout << "No Hamiltonian cycle found" << endl;
            exit(1);
        }
    }

    // 0 < c < n
    int last = stoi(argv[argc - 1]);//here last is last added node in ham_cycle path till now next new node will be linked to this

    for (int v = 1; v <= n; v++) {
        if (adj[last][v] && !visited(argc, argv, v)) {

            pid_t pid = fork();
            if (pid == 0) {
                char *newargv[MAXN + 2];
//makes new argv with old path and add new node v as it satisfies the condition 
                for (int i = 0; i < argc; i++)
                    newargv[i] = argv[i];
//way to add v in newargv
              string vs = to_string(v);
          newargv[argc] = strdup(vs.c_str());
                newargv[argc + 1] = NULL;

                execv(argv[0], newargv);
                //if going ahead throught this path complete cycle then execv returns else next statementy executes and return 1 as child process failed 
                perror("exec");
                exit(1);
            } else {
                int status;
                waitpid(pid, &status, 0);  //waits for its own child

                if ( WEXITSTATUS(status) == 0)
                    exit(0);  
                    //here we checked that if child sucessed then parent propagates it else other nodes is explored 
            }
        }
    }
//this tells us that all possible neighbour checked still no one sucssed hence failed no ham_cycle_path this way hence process fails
    exit(1);   
}
