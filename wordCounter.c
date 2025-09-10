#include<stdio.h>
#include<stdlib.h>
#include<pthread.h>
#include<string.h>
#include<stdbool.h>
#include <ctype.h>
#include <unistd.h>
#include <fcntl.h>
#include <sys/stat.h>

#define THREAD_COUNT 4
#define MAX_CHUNK_SIZE 1024*1024

typedef struct{
     int id;
     char *fileName;
     off_t start;
     off_t end;
     long local_count;
}thread_arg_t;

pthread_mutex_t count_mutex = PTHREAD_MUTEX_INITIALIZER;
long global_word_counter = 0;

bool is_whitespace(char ch){
     return ch==' ' || ch=='\0' || ch=='\n' || ch=='\t';
}


void* count_word_worker(void *arg){
     thread_arg_t *targ = (thread_arg_t *)arg;
     char *fileName = targ->fileName;
     int fd = open(fileName, O_RDONLY);
     if(fd<0)
     {
          perror("open");
          return NULL;
     }

     off_t start = targ->start;
     off_t end = targ->end;
     size_t size = end-start;
     
     lseek(fd, start, SEEK_SET);

     char *buffer = malloc(size+1);
     if(!buffer)
     {
          perror("malloc");
          return NULL;
     }
     read(fd, buffer, size);
     buffer[size] = '\0';
     
     char *scan_ptr = buffer;
     if(start!=0)
     {
          while(size>0 && !is_whitespace(*scan_ptr))
          {
               scan_ptr++;
               size--;
          }
     }

     long count_word = 0;
     int inside_word = 0;
     for(size_t i=0; i<size; i++)
     {
          if(is_whitespace(scan_ptr[i]))
          {
               if(inside_word)
               {
                    count_word++;
                    inside_word = 0;
               }
          }
          else{
               inside_word = 1;
          }
     }
     if(inside_word) count_word++;

     pthread_mutex_lock(&count_mutex);
     global_word_counter += count_word;
     pthread_mutex_unlock(&count_mutex);

     targ->local_count = count_word;
     printf("[Thread %d] Counted %ld words\n", targ->id, count_word);

    free(buffer);
    pthread_exit(NULL);
     return NULL;
}

int main(){
     char *fileName = "wordFile.txt";

     int fd = open(fileName, O_RDONLY);
     if(fd<0)
     {
          perror("open");
          return 1;
     }

     struct stat st;
     if(fstat(fd, &st)<0)
     {
          perror("fstat");
          return 1;
     }

     size_t file_size = st.st_size;
     size_t chunks_count = file_size/THREAD_COUNT;

     pthread_t worker[THREAD_COUNT];
     thread_arg_t args[THREAD_COUNT];

     for(size_t i=0; i<THREAD_COUNT; i++)
     {
          args[i].id = i;
          args[i].fileName = fileName;
          args[i].local_count = 0;
          args[i].start = i*chunks_count;
          args[i].end = (i == THREAD_COUNT - 1) ? file_size : (i + 1) * chunks_count;

          pthread_create(&worker[i], NULL, count_word_worker, &args[i]);
     }

     for(size_t i=0; i<THREAD_COUNT; i++)
     {
          pthread_join(worker[i], NULL);
     }
     printf("total word counts in the file: %ld\n", global_word_counter);
     return 0;
}