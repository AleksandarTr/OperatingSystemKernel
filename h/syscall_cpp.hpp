#ifndef _syscall_cpp
#define _syscall_cpp
#include "syscall_c.h"

void* operator new (size_t);
void operator delete (void*);

//Base class which holds everything necessary to create a thread and which should either be constructed as is or derivative and the run method overloaded
class Thread {
public:
    Thread (void (*body)(void*), void* arg);
    virtual ~Thread ();
    /*If the thread was constructed with a valid function provided in the constructor, the thread is started with that function
     *If the Thread class was inherited, the run method is started
     *If the function is called for the first time it returns the exit code of the thread creation
     *Every other time the function returns -3, because it can only be called once*/
    int start ();
    //Wrapper for the function thread_dispatch
    static void dispatch ();
    //Wrapper for the function time_sleep
    static int sleep (time_t);

protected:
    Thread ();
    //Method to be called when the thread is started and which should be overloaded if the Thread class is inherited
    virtual void run () {}

private:
    thread_t myHandle;
    void (*body)(void*); void* arg;
    static void _run(void*);
    bool started = false;
};

//Object-oriented wrapper for sem_t
class Semaphore {
public:
    Semaphore (unsigned init = 1);
    virtual ~Semaphore ();
    //Wrapper for the function sem_wait
    int wait ();
    //Wrapper for the function sem_signal
    int signal ();
    //Wrapper for the function sem_timedwait
    int timedWait (time_t);
    //Wrapper for the function sem_trywait
    int tryWait();
private:
    sem_t myHandle;
};

//Thread class which should be inherited and whose method periodicActivation is activated every period * 100 ms if the periodicActivation lasts shorter than that, otherwise it loops periodicActivation as if it were called in a while(true) loop
class PeriodicThread : public Thread {
public:
    void terminate (); //Stop the thread from executing
protected:
    PeriodicThread (time_t period);
    void run() final override;
    virtual void periodicActivation () {} //Function which is called every period * 100 ms and which should be overloaded
private:
    time_t period;
    volatile bool terminated = false;
};

class Console {
private:
    Console() = default;

public:
    //Wrapper for the global function getc
    static char getc ();
    //Wrapper for the global function putc
    static void putc (char);
};
#endif