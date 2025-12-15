#include <iostream>
#include <thread>
#include <mutex>
#include <condition_variable>
#include <queue>
#include <chrono>
#include <string>

using namespace std;


struct EventData {
    int id;
    string payload;

    EventData(int i, string s) : id(i), payload(s) {}

    EventData(const EventData&) = delete;
    EventData& operator=(const EventData&) = delete;
};


class EventMonitor {
private:
    queue<EventData*> eventQueue;
    mutex mtx;
    condition_variable cv;

public:
    void push(EventData* data) {
        {
            lock_guard<mutex> lock(mtx);
            eventQueue.push(data);
            cout << "[Поставщик]: Событие отправлено (ID: " << data->id << ")" << endl;
        }
        
        cv.notify_one(); 
    }

    EventData* pop() {
        unique_lock<mutex> lock(mtx);

        cv.wait(lock, [this]() { return !eventQueue.empty(); });

        EventData* data = eventQueue.front();
        eventQueue.pop();

        cout << "[Потребитель]: Событие получено  (ID: " << data->id << ")" << endl;

        return data;
    }
};


void producer(EventMonitor& monitor) {
    int counter = 0;
    while (true) {
        this_thread::sleep_for(chrono::seconds(1));
        EventData* newData = new EventData(++counter, "Важные данные");
        monitor.push(newData);
    }
}


void consumer(EventMonitor& monitor) {
    while (true) {
        EventData* data = monitor.pop();
        // Обработка данных
        // ...
        delete data;
    }
}

int main() {
    setlocale(LC_ALL, "");

    EventMonitor monitor;

    thread prodThread(producer, ref(monitor));
    thread consThread(consumer, ref(monitor));

    // Ожидание завершения (в данном случае бесконечный цикл)
    if (prodThread.joinable()) prodThread.join();
    if (consThread.joinable()) consThread.join();

    return 0;
}