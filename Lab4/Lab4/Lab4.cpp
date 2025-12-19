#include <iostream>
#include <vector>
#include <thread>
#include <mutex>
#include <random>
#include <atomic>
#include <chrono>
#include <memory>

using namespace std;
using namespace chrono;


const int NUM_PHILOSOPHERS = 5;
const int THINK_MIN = 50;
const int THINK_MAX = 1000;
const int EAT_MIN = 50;
const int EAT_MAX = 100;
const int SIMULATION_TIME = 5;

enum class ConflictResolutionStrategy {
    ResourceHierarchy,
    Waiter
};

class Philosopher {
public:
    Philosopher(int id,
        mutex* leftFork,
        mutex* rightFork,
        ConflictResolutionStrategy strategy,
        mutex* waiter,
        atomic<bool>& stopFlag,
        mt19937& rng,
        uniform_int_distribution<int>& thinkDist,
        uniform_int_distribution<int>& eatDist)
        : id(id),
        leftFork(leftFork),
        rightFork(rightFork),
        strategy(strategy),
        waiter(waiter),
        stopFlag(stopFlag),
        rng(rng),
        thinkDist(thinkDist),
        eatDist(eatDist),
        totalThinkingTime(0),
        totalEatingTime(0),
        successfulEats(0),
        failedAttempts(0)
    {
    }

    void dine() {
        while (!stopFlag.load()) {
            think();
            bool ate = attemptToEat();
            if (!ate) failedAttempts++;
        }
    }

    void printStats() const {
        cout << "Philosopher " << id << ":\n";
        cout << "  Thinking time: " << totalThinkingTime << " ms\n";
        cout << "  Eating time: " << totalEatingTime << " ms\n";
        cout << "  Successful meals: " << successfulEats << "\n";
        cout << "  Failed attempts: " << failedAttempts << "\n";
    }

    long long getThinkingTime() const { return totalThinkingTime; }
    long long getEatingTime() const { return totalEatingTime; }
    long long getSuccesses() const { return successfulEats; }
    long long getFailures() const { return failedAttempts; }

private:
    int id;
    mutex* leftFork;
    mutex* rightFork;
    ConflictResolutionStrategy strategy;
    mutex* waiter;
    atomic<bool>& stopFlag;
    mt19937& rng;
    uniform_int_distribution<int>& thinkDist;
    uniform_int_distribution<int>& eatDist;

    long long totalThinkingTime;
    long long totalEatingTime;
    long long successfulEats;
    long long failedAttempts;

    void think() {
        int thinkTime = thinkDist(rng);
        auto start = steady_clock::now();
        this_thread::sleep_for(milliseconds(thinkTime));
        auto end = steady_clock::now();
        totalThinkingTime += duration_cast<milliseconds>(end - start).count();
    }

    bool attemptToEat() {
        bool eaten = false;

        if (strategy == ConflictResolutionStrategy::ResourceHierarchy) {
            if (id % 2 == 0)
                eaten = pickUpForks(*leftFork, *rightFork);
            else
                eaten = pickUpForks(*rightFork, *leftFork);
        }
        else if (strategy == ConflictResolutionStrategy::Waiter) {
            unique_lock<mutex> lock(*waiter);
            eaten = pickUpForks(*leftFork, *rightFork);
        }

        if (eaten) {
            eat();
            leftFork->unlock();
            rightFork->unlock();
        }
        return eaten;
    }

    void eat() {
        int eatTime = eatDist(rng);
        auto start = steady_clock::now();
        this_thread::sleep_for(milliseconds(eatTime));
        auto end = steady_clock::now();
        totalEatingTime += duration_cast<milliseconds>(end - start).count();
        successfulEats++;
    }

    bool pickUpForks(mutex& firstFork, mutex& secondFork) {
        if (!firstFork.try_lock())
            return false;
        if (!secondFork.try_lock()) {
            firstFork.unlock();
            return false;
        }
        return true;
    }
};


class Table {
public:
    Table(int numPhilosophers,
        ConflictResolutionStrategy strategy,
        int thinkMin,
        int thinkMax,
        int eatMin,
        int eatMax,
        int simulationTime)
        : numPhilosophers(numPhilosophers),
        strategy(strategy),
        thinkDist(thinkMin, thinkMax),
        eatDist(eatMin, eatMax),
        simulationTime(simulationTime),
        stopFlag(false),
        rng(random_device{}())
    {

        for (int i = 0; i < numPhilosophers; ++i)
            forks.push_back(make_unique<mutex>());

        for (int i = 0; i < numPhilosophers; ++i) {
            philosophers.push_back(make_unique<Philosopher>(
                i,
                forks[i].get(),
                forks[(i + 1) % numPhilosophers].get(),
                strategy,
                &waiter,
                stopFlag,
                rng,
                thinkDist,
                eatDist
            ));
        }
    }

    void startDinner() {
        for (auto& p : philosophers)
            threads.emplace_back(&Philosopher::dine, p.get());

        this_thread::sleep_for(seconds(simulationTime));
        stopFlag.store(true);

        for (auto& t : threads)
            if (t.joinable()) t.join();
    }

    void printStatistics() const {
        cout << "\nSimulation Results:\n";
        long long totalThinking = 0;
        long long totalEating = 0;
        long long totalSuccess = 0;
        long long totalFailures = 0;

        for (const auto& p : philosophers) {
            p->printStats();
            totalThinking += p->getThinkingTime();
            totalEating += p->getEatingTime();
            totalSuccess += p->getSuccesses();
            totalFailures += p->getFailures();
        }

        cout << "\nTotal Statistics:\n";
        cout << "  Total thinking time: " << totalThinking << " ms\n";
        cout << "  Total eating time: " << totalEating << " ms\n";
        cout << "  Successful meals: " << totalSuccess << "\n";
        cout << "  Failed attempts: " << totalFailures << "\n";
        cout << "  Throughput: "
            << static_cast<long double>(totalSuccess) / simulationTime
            << " meals/sec\n";
    }

private:
    int numPhilosophers;
    ConflictResolutionStrategy strategy;
    vector<unique_ptr<mutex>> forks;
    vector<unique_ptr<Philosopher>> philosophers;
    vector<thread> threads;
    uniform_int_distribution<int> thinkDist;
    uniform_int_distribution<int> eatDist;
    mt19937 rng;
    int simulationTime;
    atomic<bool> stopFlag;
    mutex waiter;
};


int main() {
    ConflictResolutionStrategy strategy = ConflictResolutionStrategy::ResourceHierarchy;

    cout << "Dining Philosophers Simulation\n";
    cout << "Number of philosophers: " << NUM_PHILOSOPHERS << "\n";
    cout << "Strategy: ResourceHierarchy\n";
    cout << "Think time: " << THINK_MIN << "-" << THINK_MAX << " ms\n";
    cout << "Eat time: " << EAT_MIN << "-" << EAT_MAX << " ms\n";
    cout << "Simulation: " << SIMULATION_TIME << " s\n\n";

    Table table(NUM_PHILOSOPHERS, strategy, THINK_MIN, THINK_MAX, EAT_MIN, EAT_MAX, SIMULATION_TIME);
    table.startDinner();
    table.printStatistics();

    return 0;
}
