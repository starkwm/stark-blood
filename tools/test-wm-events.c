// Exercise the actual private callbacks without opening SkyLight or exporting test hooks.
#include "../pkg/skylight_wm/src/skylight_wm_shim.c"
#include <assert.h>

static int subscriptions;
static bool refuse_connection;

static int add(Notify fn, ID code, void *context) {
    assert(fn && code && context);
    ++subscriptions;
    return 0;
}

static int remove_code(Notify fn, ID code, void *context) {
    assert(fn && code && context);
    --subscriptions;
    return 0;
}

static int connection(CID c, ConnectionNotify fn, ID code, void *context) {
    assert(c && fn && code == 1204 && context);
    return refuse_connection;
}

static mach_port_t queue_port;
static int queued;

static int event_port_stub(CID c, mach_port_t *port) {
    assert(c);
    *port = queue_port;
    return 0;
}

static CFTypeRef next_event(CID c) {
    assert(c);
    return queued ? (--queued, CFRetain(kCFBooleanTrue)) : NULL;
}

// Queues two events behind one port message, then runs the main loop briefly.
static void signal_queue(void) {
    mach_msg_header_t message = {
        .msgh_bits = MACH_MSGH_BITS(MACH_MSG_TYPE_MAKE_SEND, 0),
        .msgh_size = sizeof message,
        .msgh_remote_port = queue_port,
    };
    queued = 2;
    assert(!mach_msg(&message, MACH_SEND_MSG, sizeof message, 0, MACH_PORT_NULL, 0, MACH_PORT_NULL));
    CFRunLoopRunInMode(kCFRunLoopDefaultMode, 0.05, false);
}

static void install_stubs(void) {
    assert(!mach_port_allocate(mach_task_self(), MACH_PORT_RIGHT_RECEIVE, &queue_port));
    SLSGetEventPort = event_port_stub;
    SLEventCreateNextEvent = next_event;
    cid = 1;
    SLSRegisterNotifyProc = add;
    SLSRemoveNotifyProc = remove_code;
    SLSRegisterConnectionNotifyProc = connection;
    SLSRemoveConnectionNotifyProc = connection;
}

static void *deliver(void *token) {
    uint8_t data[13] = {[1] = 37, [9] = 42};
    notify(1325, data + 1, 11, token);
    notify(804, data + 2, 4, token);
    notify(806, data + 1, 4, token);
    notify(1326, data + 1, 12, token);
    connection_notify(1204, NULL, 0, token, 1);
    return NULL;
}

int main(void) {
    pthread_once(&once, install_stubs);
    refuse_connection = true;
    assert(!stark_wm_start() && !subscriptions && stark_wm_fd() == -1);
    refuse_connection = false;
    assert(stark_wm_start() && subscriptions == 13);
    assert(!stark_wm_start());
    signal_queue();
    assert(!queued);
    assert(fcntl(reader, F_GETFD) & FD_CLOEXEC);
    assert(fcntl(writer, F_GETFL) & O_NONBLOCK);
    pthread_t worker;
    void *token = (void *)epoch;
    assert(!pthread_create(&worker, NULL, deliver, token));
    assert(!pthread_join(worker, NULL));
    Packet e;
    assert(stark_wm_read(&e) && e.code == 806 && e.window == 37);
    assert(stark_wm_read(&e) && e.code == 1326 && e.window == 42);
    assert(stark_wm_read(&e) && e.code == 1204 && !e.window);
    assert(!stark_wm_read(&e));
    stark_wm_stop();
    signal_queue();
    assert(queued == 2);
    assert(stark_wm_start());
    deliver(token);
    assert(!stark_wm_read(&e));
    for (int i = 0; i < 100000; ++i) notify(1401, NULL, 0, (void *)epoch);
    int refresh = 0;
    while (stark_wm_read(&e)) {
        if (!e.code) ++refresh;
        else assert(e.code == 1401);
    }
    assert(refresh == 1);
    stark_wm_stop();
    assert(!subscriptions);
}
