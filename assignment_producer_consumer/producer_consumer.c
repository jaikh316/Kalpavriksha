
#include <stdio.h>
#include <stdlib.h>
#include <pthread.h>
#include <stdbool.h>
#include <limits.h>
#include <errno.h>

#define MAX_ELEMENTS 100000
#define MAX_THREADS 10
#define MAX_CAPACITY 1000

typedef struct {
    int *data;
    int capacity;
    int front;
    int rear;
    int count;

    pthread_mutex_t mutex;
    pthread_cond_t not_full;
    pthread_cond_t not_empty;

    int producers_finished;
    int total_producers;
} Buffer;

typedef struct {
    int *values;
    int start_index;
    int end_index;
    Buffer *buffer;
} ProducerArgs;

typedef struct {
    Buffer *buffer;
    long long *total_sum;
    int *total_consumed;
    pthread_mutex_t *result_mutex;
} ConsumerArgs;

int initializeBuffer(Buffer *buffer, int capacity);
int insert(Buffer *buffer, int value);
int removeElement(Buffer *buffer, int *value);
void destroyBuffer(Buffer *buffer);

void *produce(void *arg);
void *consume(void *arg);

int initializeBuffer(Buffer *buffer, int capacity) {
    buffer->data = malloc(capacity * sizeof(int));

    if (buffer->data == NULL) {
        return 0;
    }

    buffer->capacity = capacity;
    buffer->front = 0;
    buffer->rear = 0;
    buffer->count = 0;
    buffer->producers_finished = 0;
    buffer->total_producers = 0;

    if (pthread_mutex_init(&buffer->mutex, NULL) != 0) {
        free(buffer->data);
        return 0;
    }

    if (pthread_cond_init(&buffer->not_full, NULL) != 0) {
        pthread_mutex_destroy(&buffer->mutex);
        free(buffer->data);
        return 0;
    }

    if (pthread_cond_init(&buffer->not_empty, NULL) != 0) {
        pthread_cond_destroy(&buffer->not_full);
        pthread_mutex_destroy(&buffer->mutex);
        free(buffer->data);
        return 0;
    }

    return 1;
}

int insert(Buffer *buffer, int value) {
    pthread_mutex_lock(&buffer->mutex);

    while (buffer->count == buffer->capacity) {
        pthread_cond_wait(&buffer->not_full, &buffer->mutex);
    }

    buffer->data[buffer->rear] = value;

    buffer->rear = (buffer->rear + 1) % buffer->capacity;
    buffer->count++;

    pthread_cond_signal(&buffer->not_empty);

    pthread_mutex_unlock(&buffer->mutex);

    return 1;
}

int removeElement(Buffer *buffer, int *value) {
    pthread_mutex_lock(&buffer->mutex);

    while (buffer->count == 0 &&
           buffer->producers_finished < buffer->total_producers) {
        pthread_cond_wait(&buffer->not_empty, &buffer->mutex);
    }

    if (buffer->count == 0) {
        pthread_mutex_unlock(&buffer->mutex);
        return 0;
    }

    *value = buffer->data[buffer->front];

    buffer->front = (buffer->front + 1) % buffer->capacity;
    buffer->count--;

    pthread_cond_signal(&buffer->not_full);

    pthread_mutex_unlock(&buffer->mutex);

    return 1;
}

void *produce(void *arg) {
    ProducerArgs *producer = (ProducerArgs *)arg;

    for (int index = producer->start_index;
         index < producer->end_index;
         index++) {

        insert(producer->buffer, producer->values[index]);
    }

    pthread_mutex_lock(&producer->buffer->mutex);

    producer->buffer->producers_finished++;

    if (producer->buffer->producers_finished ==
        producer->buffer->total_producers) {

        pthread_cond_broadcast(&producer->buffer->not_empty);
    }

    pthread_mutex_unlock(&producer->buffer->mutex);

    return NULL;
}

void *consume(void *arg) {
    ConsumerArgs *consumer = (ConsumerArgs *)arg;

    int value;

    while (removeElement(consumer->buffer, &value)) {

        pthread_mutex_lock(consumer->result_mutex);

        (*consumer->total_consumed)++;
        (*consumer->total_sum) += value;

        pthread_mutex_unlock(consumer->result_mutex);
    }

    return NULL;
}

void destroyBuffer(Buffer *buffer) {
    pthread_cond_destroy(&buffer->not_empty);
    pthread_cond_destroy(&buffer->not_full);
    pthread_mutex_destroy(&buffer->mutex);

    free(buffer->data);
}

int main(void) {
    int number_of_elements;
    int number_of_producers;
    int number_of_consumers;
    int buffer_capacity;

    if (scanf("%d %d %d %d",
              &number_of_elements,
              &number_of_producers,
              &number_of_consumers,
              &buffer_capacity) != 4) {
        fprintf(stderr, "Invalid input.\n");
        return EXIT_FAILURE;
    }

    if (number_of_elements < 1 ||
        number_of_elements > MAX_ELEMENTS ||
        number_of_producers < 1 ||
        number_of_producers > MAX_THREADS ||
        number_of_consumers < 1 ||
        number_of_consumers > MAX_THREADS ||
        buffer_capacity < 1 ||
        buffer_capacity > MAX_CAPACITY) {

        fprintf(stderr, "Input constraints violated.\n");
        return EXIT_FAILURE;
    }

    int *values = malloc(number_of_elements * sizeof(int));

    if (values == NULL) {
        fprintf(stderr, "Memory allocation failed.\n");
        return EXIT_FAILURE;
    }

    for (int index = 0; index < number_of_elements; index++) {
        if (scanf("%d", &values[index]) != 1 ||
            values[index] <= 0) {

            fprintf(stderr, "Invalid input element.\n");
            free(values);
            return EXIT_FAILURE;
        }
    }

    Buffer buffer;

    if (!initializeBuffer(&buffer, buffer_capacity)) {
        fprintf(stderr, "Buffer initialization failed.\n");
        free(values);
        return EXIT_FAILURE;
    }

    buffer.total_producers = number_of_producers;

    pthread_t producer_threads[MAX_THREADS];
    pthread_t consumer_threads[MAX_THREADS];

    ProducerArgs producer_args[MAX_THREADS];
    ConsumerArgs consumer_args[MAX_THREADS];

    int total_consumed = 0;
    long long total_sum = 0;

    pthread_mutex_t result_mutex;

    if (pthread_mutex_init(&result_mutex, NULL) != 0) {
        destroyBuffer(&buffer);
        free(values);
        fprintf(stderr, "Result mutex initialization failed.\n");
        return EXIT_FAILURE;
    }

    int base_elements = number_of_elements / number_of_producers;
    int extra_elements = number_of_elements % number_of_producers;

    int current_index = 0;
    int created_producers = 0;
    int created_consumers = 0;

    for (int index = 0; index < number_of_consumers; index++) {

        consumer_args[index].buffer = &buffer;
        consumer_args[index].total_sum = &total_sum;
        consumer_args[index].total_consumed = &total_consumed;
        consumer_args[index].result_mutex = &result_mutex;

        int error = pthread_create(
            &consumer_threads[index],
            NULL,
            consume,
            &consumer_args[index]
        );

        if (error != 0) {
            fprintf(stderr, "Consumer thread creation failed.\n");
            goto cleanup;
        }

        created_consumers++;
    }

    for (int index = 0; index < number_of_producers; index++) {

        int assigned_elements = base_elements;

        if (index < extra_elements) {
            assigned_elements++;
        }

        producer_args[index].values = values;
        producer_args[index].start_index = current_index;
        producer_args[index].end_index =
            current_index + assigned_elements;
        producer_args[index].buffer = &buffer;

        current_index += assigned_elements;

        int error = pthread_create(
            &producer_threads[index],
            NULL,
            produce,
            &producer_args[index]
        );

        if (error != 0) {
            fprintf(stderr, "Producer thread creation failed.\n");

            pthread_mutex_lock(&buffer.mutex);

            buffer.total_producers = created_producers;

            if (created_producers == 0 ||
                buffer.producers_finished == created_producers) {
                pthread_cond_broadcast(&buffer.not_empty);
            }

            pthread_mutex_unlock(&buffer.mutex);

            goto cleanup;
        }

        created_producers++;
    }

    for (int index = 0; index < created_producers; index++) {
        pthread_join(producer_threads[index], NULL);
    }

    for (int index = 0; index < created_consumers; index++) {
        pthread_join(consumer_threads[index], NULL);
    }

    printf("Total elements consumed: %d\n", total_consumed);
    printf("Sum of elements: %lld\n", total_sum);

cleanup:

    for (int index = 0; index < created_producers; index++) {
        if (pthread_join(producer_threads[index], NULL) == 0) {
            /* Already joined or joined during cleanup. */
        }
    }

    /*
       Consumer threads must be joined before destroying
       shared synchronization resources.
    */

    if (created_producers > 0) {
        /* All created producers have completed. */
    }

    for (int index = 0; index < created_consumers; index++) {
        pthread_join(consumer_threads[index], NULL);
    }

    pthread_mutex_destroy(&result_mutex);
    destroyBuffer(&buffer);
    free(values);

    return EXIT_SUCCESS;
}
