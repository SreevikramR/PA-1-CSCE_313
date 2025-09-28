

/*
        Original author of the starter code
        Tanzir Ahmed
        Department of Computer Science & Engineering
        Texas A&M University
        Date: 2/8/20

        Please include your Name, UIN, and the date below
        Name: Sreevikram Rajaraman
        UIN: 733006646
        Date: Sep 28 2025
*/
#include <sstream>
#include <fstream>
#include <sys/stat.h>
#include <sys/wait.h>

#include "FIFORequestChannel.h"
#include "common.h"

using namespace std;

int main(int argc, char *argv[]) {
    int opt;
    int p = 1;
    double t = 0.0;
    int e = 1;
    bool person_flag = false;
    bool time_flag = false;
    bool ecg_flag = false;
    bool file_flag = false;
    int buffercapacity = MAX_MESSAGE;
    bool create_flag = false;

    string filename = "";
    while ((opt = getopt(argc, argv, "p:t:e:f:m:c")) != -1) {
        switch (opt) {
            case 't':
                t = atof(optarg);
                time_flag = true;
                break;
            case 'p':
                p = atoi(optarg);
                person_flag = true;
                break;
            case 'f':
                filename = optarg;
                file_flag = true;
                break;
            case 'e':
                e = atoi(optarg);
                ecg_flag = true;
                break;
            case 'c':
                create_flag = true;
                break;
            case 'm':
                buffercapacity = atoi(optarg);
                break;
        }
    }

    pid_t pid = fork();

    if (pid < 0) {
        perror("Forking error");
        exit(1);
    } else if (pid == 0) {  // child process becomes the server
        string buffer_str = to_string(buffercapacity);
        char* cmd[] = {(char*)"./server", (char*)"-m", (char*)buffer_str.c_str(), nullptr};
        execvp("./server", cmd);
        cerr << "exec failed";
        exit(1);
    }

    char *buf = new char[buffercapacity];
    // parent continues as the client
    FIFORequestChannel chan("control", FIFORequestChannel::CLIENT_SIDE);
    FIFORequestChannel *runningChannel = &chan;
    FIFORequestChannel *new_chan = nullptr;

    if (create_flag) {
        MESSAGE_TYPE m = NEWCHANNEL_MSG;
        chan.cwrite(&m, sizeof(MESSAGE_TYPE));
        char new_name[100];
        chan.cread(new_name, sizeof(new_name));
        new_chan = new FIFORequestChannel(new_name, FIFORequestChannel::CLIENT_SIDE);
        runningChannel = new_chan;
        cout << "New channel created: " << new_name << endl;
    }

    if (person_flag && time_flag && ecg_flag) {
        datamsg x(p, t, e);  // message to be sent

        memcpy(buf, &x, sizeof(datamsg));
        runningChannel->cwrite(buf, sizeof(datamsg));  // question
        double reply;
        runningChannel->cread(&reply, sizeof(double));  // answer
        cout << "For person " << p << ", at time " << t << ", the value of ecg " << e << " is " << reply << endl;
    } else if (person_flag && !time_flag && !ecg_flag) {
        datamsg x(p, t, e);
        double ecgno_ans_1;
        double ecgno_ans_2;

        mkdir("received", 0777);
        ofstream ofile("received/x1.csv");

        for (int i = 0; i < 1000; i++) {
            runningChannel->cwrite(&x, sizeof(datamsg));
            runningChannel->cread(&ecgno_ans_1, sizeof(double));

            x.ecgno = 2;
            runningChannel->cwrite(&x, sizeof(datamsg));
            runningChannel->cread(&ecgno_ans_2, sizeof(double));

            ofile << x.seconds << ',' << ecgno_ans_1 << ',' << ecgno_ans_2 << endl;

            x.seconds += 0.004;
            x.ecgno = 1;
        }
        ofile.close();
        cout << "Generated received/x1.csv for patient " << p << endl;

    } else if (file_flag) {
        filemsg fm(0, 0);
        string fname = filename;
        int len = sizeof(filemsg) + (fname.size() + 1);
        char* request_buf = new char[len];
        memcpy(request_buf, &fm, sizeof(filemsg));
        strcpy(request_buf + sizeof(filemsg), fname.c_str());
        runningChannel->cwrite(request_buf, len);
        delete[] request_buf;

        __int64_t size;
        runningChannel->cread(&size, sizeof(__int64_t));
        cout << "The size of the file " << filename << " is " << size << " bytes" << endl;

        __int64_t start = 0;

        mkdir("received", 0777);
        string output_filepath = "received/" + filename;
        ofstream output_file(output_filepath, ios::binary);

        while (start < size) {
            __int64_t chunk_size = min((__int64_t)buffercapacity, size - start);
            fm.offset = start;
            fm.length = chunk_size;

            int req_len = sizeof(filemsg) + (fname.size() + 1);
            char* chunk_req_buf = new char[req_len];
            memcpy(chunk_req_buf, &fm, sizeof(filemsg));
            strcpy(chunk_req_buf + sizeof(filemsg), fname.c_str());
            runningChannel->cwrite(chunk_req_buf, req_len);
            delete[] chunk_req_buf;

            runningChannel->cread(buf, chunk_size);
            output_file.write(buf, chunk_size);

            start += chunk_size;
        }
        output_file.close();
        cout << "File " << filename << " saved to " << output_filepath << endl;
    }

    delete[] buf;

    // closing the channel
    MESSAGE_TYPE m = QUIT_MSG;
    runningChannel->cwrite(&m, sizeof(MESSAGE_TYPE));

    if(create_flag){
        delete runningChannel;
        chan.cwrite(&m, sizeof(MESSAGE_TYPE)); // Also quit the control channel
    }

    wait(NULL); // Waiting for server to exit
    cout << "Client is done" << endl;
    return 0;
}

