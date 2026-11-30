#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <stdbool.h>
#define INITIAL_HASH_CAPACITY 100
#define INPUT_LINE_SIZE 512
#define COMMAND_SIZE 16
#define VALUE_SIZE 256
#define MAX_CAPACITY 1000
#define MIN_CAPACITY 1
typedef struct Node {
    int key;
    char *data;
    struct Node *previous;
    struct Node *next;
} Node;

typedef struct HashEntry {
    int key;
    Node *node;
    struct HashEntry *next;
} HashEntry;

typedef struct LRUCache {
    int capacity;
    int size;
    Node *head;
    Node *tail;
    HashEntry **hashTable;
    int hashCapacity;
} LRUCache;


int hashFunction(int key, int hashCapacity) {
    return ((unsigned int)key) % hashCapacity;
}


Node *findNode(LRUCache *cache, int key) {
    int bucketIndex = hashFunction(key, cache->hashCapacity);
    HashEntry *currentEntry = cache->hashTable[bucketIndex];

    while(currentEntry != NULL) {
        if (currentEntry->key == key) {
            return currentEntry->node;
        }
        currentEntry = currentEntry->next;
    }
    return NULL;
}


bool resizeHashTable(LRUCache *cache) {
    int newCapacity = cache->hashCapacity * 2;
    HashEntry **newTable = calloc(newCapacity, sizeof(HashEntry *));
    if(newTable == NULL) {
        return false;
    }

    for(int bucketIndex = 0; bucketIndex < cache->hashCapacity; bucketIndex++) {
        HashEntry *currentEntry = cache->hashTable[bucketIndex];
        while (currentEntry != NULL) {
            HashEntry *nextEntry = currentEntry->next;
            int newBucketIndex = hashFunction(currentEntry->key, newCapacity);
            currentEntry->next = newTable[newBucketIndex];
            newTable[newBucketIndex] = currentEntry;
            currentEntry = nextEntry;
        }
    }

    free(cache->hashTable);
    cache->hashTable = newTable;
    cache->hashCapacity = newCapacity;
    return true;
}


bool insertHashEntry(LRUCache *cache, int key, Node *node) {

    if((cache->size + 1) * 4 > cache->hashCapacity * 3) {
        if (!resizeHashTable(cache)) {
            return false;
        }
    }

    int bucketIndex = hashFunction(key, cache->hashCapacity);
    HashEntry *newEntry = malloc(sizeof(HashEntry));
    if (newEntry == NULL) {
        return false;
    }

    newEntry->key = key;
    newEntry->node = node;
    newEntry->next = cache->hashTable[bucketIndex];
    cache->hashTable[bucketIndex] = newEntry;
    return true;
}


bool removeHashEntry(LRUCache *cache, int key) {
    int bucketIndex = hashFunction(key, cache->hashCapacity);
    HashEntry **currentEntry = &cache->hashTable[bucketIndex];
    while(*currentEntry != NULL) {
        if((*currentEntry)->key == key) {
            HashEntry *entryToDelete = *currentEntry;
            *currentEntry = entryToDelete->next;
            free(entryToDelete);
            return true;
        }
        currentEntry = &((*currentEntry)->next);
    }
    return false;
}

Node *createNode(int key, const char *data) {
    Node *newNode = malloc(sizeof(Node));
    if(newNode == NULL) {
        return NULL;
    }

    newNode->data = malloc(strlen(data) + 1);

    if(newNode->data == NULL) {
        free(newNode);
        return NULL;
    }

    strcpy(newNode->data, data);
    newNode->key = key;
    newNode->previous = NULL;
    newNode->next = NULL;
    return newNode;
}


void insertAtFront(LRUCache *cache, Node *newNode) {
    newNode->previous = NULL;
    newNode->next = cache->head;
    if (cache->head != NULL) {
        cache->head->previous = newNode;
    }
    else {
        cache->tail = newNode;
    }
    cache->head = newNode;
}


void removeNode(LRUCache *cache, Node *targetNode) {
    if (targetNode->previous != NULL) {
        targetNode->previous->next = targetNode->next;
    }
    else {
        cache->head = targetNode->next;
    }

    if (targetNode->next != NULL) {
        targetNode->next->previous = targetNode->previous;
    }
    else {
        cache->tail = targetNode->previous;
    }

    targetNode->previous = NULL;
    targetNode->next = NULL;
}


void moveToFront(LRUCache *cache, Node *targetNode) {
    if (cache->head == targetNode) {
        return;
    }
    removeNode(cache, targetNode);
    insertAtFront(cache, targetNode);
}


void removeLRU(LRUCache *cache) {
    if (cache->tail == NULL) {
        return;
    }
    Node *leastRecentlyUsed = cache->tail;
    removeHashEntry(cache, leastRecentlyUsed->key);
    removeNode(cache, leastRecentlyUsed);
    free(leastRecentlyUsed->data);
    free(leastRecentlyUsed);
    cache->size--;
}

LRUCache *createCache(int capacity) {
    if(capacity < MIN_CAPACITY || capacity > MAX_CAPACITY) {
        return NULL;
    }

    LRUCache *newCache = malloc(sizeof(LRUCache));
    if(newCache == NULL) {
        return NULL;
    }

    newCache->capacity = capacity;
    newCache->size = 0;
    newCache->head = NULL;
    newCache->tail = NULL;
    newCache->hashCapacity = INITIAL_HASH_CAPACITY;

    newCache->hashTable = calloc(newCache->hashCapacity, sizeof(HashEntry *));

    if(newCache->hashTable == NULL) {
        free(newCache);
        return NULL;
    }
    return newCache;
}

char *get(LRUCache *cache, int key) {
    if (cache == NULL) {
        return NULL;
    }
    Node *targetNode = findNode(cache, key);
    if (targetNode == NULL) {
        return NULL;
    }
    moveToFront(cache, targetNode);
    return targetNode->data;
}


void put(LRUCache *cache, int key, const char *value) {
    if(cache == NULL || value == NULL) {
        return;
    }
    Node *existingNode = findNode(cache, key);
    if(existingNode != NULL) {
        char *newData = malloc(strlen(value) + 1);
        if(newData == NULL) {
            return;
        }
        strcpy(newData, value);
        free(existingNode->data);
        existingNode->data = newData;
        moveToFront(cache, existingNode);
        return;
    }

    Node *newNode = createNode(key, value);
    if(newNode == NULL) {
        return;
    }
    if(!insertHashEntry(cache, key, newNode)) {
        free(newNode->data);
        free(newNode);
        return;
    }

    if(cache->size == cache->capacity) {
        removeLRU(cache);
    }
    insertAtFront(cache, newNode);
    cache->size++;
}

void freeCache(LRUCache *cache) {
    if(cache == NULL) {
        return;
    }
    Node *currentNode = cache->head;
    while(currentNode != NULL) {
        Node *nextNode = currentNode->next;
        free(currentNode->data);
        free(currentNode);
        currentNode = nextNode;
    }
    for(int bucketIndex = 0; bucketIndex < cache->hashCapacity; bucketIndex++) {
        HashEntry *currentEntry = cache->hashTable[bucketIndex];
        while(currentEntry != NULL) {
            HashEntry *nextEntry = currentEntry->next;
            free(currentEntry);
            currentEntry = nextEntry;
        }
    }
    free(cache->hashTable);
    free(cache);
}

void handleCreateCache(LRUCache **cache, char *inputLine) {
    int capacity;
    char command[COMMAND_SIZE];
    if(sscanf(inputLine, "%15s %d", command, &capacity) != 2) {
        fprintf(stderr, "Invalid createCache command.\n");
        return;
    }

    LRUCache *newCache = createCache(capacity);
    if(newCache == NULL) {
        fprintf(stderr, "Unable to create cache.\n");
        return;
    }
    freeCache(*cache);
    *cache = newCache;
}

void handlePutCommand(LRUCache *cache, char *inputLine) {
    int key;
    char value[VALUE_SIZE];
    char command[COMMAND_SIZE];

    if(sscanf(inputLine, "%15s %d %255s", command, &key, value) != 3) {
        fprintf(stderr, "Invalid put command.\n");
        return;
    }
    if(cache == NULL) {
        fprintf(stderr, "Create a cache first.\n");
        return;
    }
    put(cache, key, value);
}

void handleGetCommand(LRUCache *cache, char *inputLine) {
    int key;
    char command[COMMAND_SIZE];
    if(sscanf(inputLine, "%15s %d", command, &key) != 2) {
        fprintf(stderr, "Invalid get command.\n");
        return;
    }

    if(cache == NULL) {
        printf("NULL\n");
        return;
    }

    char *result = get(cache, key);
    if(result != NULL) {
        printf("%s\n", result);
    } else {
        printf("NULL\n");
    }
}

bool processCommand(LRUCache **cache, char *inputLine) {
    char command[COMMAND_SIZE];

    if(sscanf(inputLine, "%15s", command) != 1) {
        return true;
    }

    if(strcmp(command, "createCache") == 0) {
        handleCreateCache(cache, inputLine);
    }
    else if(strcmp(command, "put") == 0) {
        handlePutCommand(*cache, inputLine);
    }
    else if(strcmp(command, "get") == 0) {
        handleGetCommand(*cache, inputLine);
    }
    else if(strcmp(command, "exit") == 0) {
        return false;
    }
    else {
        fprintf(stderr, "Unknown command.\n");
    }

    return true;
}
void clearInputBuffer(void) {
    int character;
    while((character = getchar()) != '\n' && character != EOF) {
        // Discard remaining characters.
    }
}
int main(void) {
    LRUCache *cache = NULL;
    char inputLine[INPUT_LINE_SIZE];
    while(true) {
        if(fgets(inputLine, sizeof(inputLine), stdin) == NULL) {
            break;
        }
        if(strchr(inputLine, '\n') == NULL) {
            int nextCharacter = getchar();
            if(nextCharacter != '\n' && nextCharacter != EOF) {
                fprintf(stderr, "Input line is too long.\n");
                clearInputBuffer();
                continue;
            }
        }
        if(!processCommand(&cache, inputLine)) {
            break;
        }
    }
    freeCache(cache);
    return 0;
}
