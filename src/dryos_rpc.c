#include <stddef.h>

#include "config-defines.h"
#include "dryos.h"
#include "dryos_rpc.h"

#if defined(CONFIG_DIGIC_78X) && defined(CONFIG_RPC)

// This sem guards against having multiple RPC
// requests in flight at once.
//
// In order to ensure clear_RPC_request() gets called,
// we wrap the real target func in do_RPC().  The args
// to that are passed in, and setup by cpu0, the code runs
// on cpu1.
//
// We copy the args and work from those to ensure the args
// remain valid for the lifetime of the RPC request.
//
// This means the caller of request_RPC() doesn't need to
// care about param lifetime or semaphores (other than
// checking the return value from request_RPC()).
struct semaphore *RPC_sem; // initialised in boot_pre_init_task()

// storage for RPC params must remain valid until cpu1 completes request,
// don't trust the caller to do this.
static struct RPC_args RPC_args = {0};

extern int _request_RPC(void (*f)(void *), void *o);

// this gets run by the other cpu
static void do_RPC(void *args)
{
    extern int clear_RPC_request(void);
    struct RPC_args *a = (struct RPC_args *)args;
    if (a->RPC_func == 0)
    {
        // repeat_RPC() came just after the request was completed
        clear_RPC_request();
        return;
    }
    a->RPC_func(a->RPC_arg);
    clear_RPC_request();
    a->RPC_func = 0;
    a->RPC_arg = 0;
    // request complete, cpu1 releases sem
    give_semaphore(RPC_sem);
}

// The DryOS _request_RPC() will call the passed function forever,
// if you don't manually clear the request.  We wrap this via
// do_RPC() to avoid mistakes.  Consequently, the _request_RPC() stub
// shouldn't be used.
//
// Note the param must fit in a single reg, _request_RPC() can only be used
// to call funcs taking 1 param, since the func pointer is called via "blx r1".
// Notably, ARM calling convention will pack small structs into r0-r3.
int request_RPC(struct RPC_args *args)
{
    // we can only have one request in flight, cpu0 takes sem
    int sem_res = take_semaphore(RPC_sem, 0);
    if (sem_res != 0)
        return -1;

    RPC_args.RPC_func = args->RPC_func;
    RPC_args.RPC_arg = args->RPC_arg;

    int status = _request_RPC(do_RPC, (void *)&RPC_args);
    return status;
}

// The same for a caller that has interrupts off and must not wait for the
// semaphore: returns RPC_BUSY, and does nothing, while a request is in flight.
int request_RPC_now(struct RPC_args *args)
{
    if (take_semaphore_now(RPC_sem) != 0)
        return RPC_BUSY;

    // the function last: a repeated request can be on its way still, see do_RPC()
    RPC_args.RPC_arg = args->RPC_arg;
    __atomic_store_n(&RPC_args.RPC_func, args->RPC_func, __ATOMIC_SEQ_CST);
    return _request_RPC(do_RPC, (void *)&RPC_args);
}

// Sends the request in flight once more. DryOS has one slot for requests, and
// drops a new one, returning 0, while an earlier one (Canon's, too) is still in
// it. If ours did get through, the slot is ours and nothing happens.
void repeat_RPC(void)
{
    _request_RPC(do_RPC, (void *)&RPC_args);
}

#endif // CONFIG_DIGIC_78X && CONFIG_RPC
