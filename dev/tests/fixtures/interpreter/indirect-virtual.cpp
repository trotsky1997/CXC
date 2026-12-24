struct Consumer {
    virtual int apply(int value) = 0;
    virtual ~Consumer() {}
};
struct Add : Consumer {
    int bias;
    explicit Add(int amount) : bias(amount) {}
    int apply(int value) override { return value + bias; }
};
int dispatch(Consumer& consumer, int value) { return consumer.apply(value); }
int main() { Add add(2); return dispatch(add, 40); }
