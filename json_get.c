#include <curl/curl.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <time.h>
#include <unistd.h>

struct http_response_buffer {
  char *data;
  size_t size;
};

void data_cleanup(struct http_response_buffer *buffer) {
  if (buffer->data) {
    free(buffer->data);
    buffer->data = NULL;
  }
}

/*
write_callback paramaters
  incoming_data - pointer to received data
  size - size of single data element
  nmemb - number of elements received
  client_data - used to point to previously defined memory buffer structure
*/

static size_t write_callback(void *incoming_data, size_t size, size_t nmemb,
                             void *client_data) {
  size_t bytes_received = size * nmemb;
  struct http_response_buffer *memory_buffer =
      (struct http_response_buffer *)client_data;

  char *ptr =
      realloc(memory_buffer->data, memory_buffer->size + bytes_received +
                                       1); // + 1 for \0 terminator
  if (ptr == NULL) {
    fprintf(stderr, "Not enough memory\n");
    data_cleanup(memory_buffer);
    return 0; // 0 bytes handled
  }
  memory_buffer->data = ptr;
  memcpy(&(memory_buffer->data[memory_buffer->size]), incoming_data,
         bytes_received);
  memory_buffer->size += bytes_received;
  memory_buffer->data[memory_buffer->size] = '\0';

  return bytes_received;
}

void help_message() {
  fprintf(stderr,
          "use flags:\n"
          "\t-u <url_addr>:       specify url address |"
          " ex. -u https://192.168.0.1/end/point\n"
          "\t-f <filepath>:       specify output into existing absolute path |"
          " ex. -f /tmp/output.json | optional\n"
          "\t-t <duration>:       duration until timeout in s | optional\n"
          "\t-j                   enforce JSON-like validation\n");
}

int main(int argc, char **argv) {
  if (argc == 1) {
    help_message();
    return 1;
  }

  // flag variable declaration
  char *url_addr = NULL;
  char *filepath = NULL;
  int duration = 0;
  int check_json = 0;

  // initializing struct values
  struct http_response_buffer chunk;
  chunk.data = NULL;
  chunk.size = 0;

  int flags;
  while ((flags = getopt(argc, argv, "u:f:t:j")) != -1)
    switch (flags) {
    case 'u':
      url_addr = optarg;
      break;
    case 'f':
      filepath = optarg;
      break;
    case 't':
      duration = atoi(optarg);
      break;
    case 'j':
      check_json = 1;
      break;
    default:
      help_message();
      abort();
    }

  if (!url_addr) {
    fprintf(stderr, "Error: -u <url_addr> is required\n");
    help_message();
    return 1;
  }

  CURL *curl;
  CURLcode res;

  curl_global_init(CURL_GLOBAL_ALL);
  curl = curl_easy_init();

  if (curl) {
    curl_easy_setopt(curl, CURLOPT_URL, url_addr);
    curl_easy_setopt(curl, CURLOPT_WRITEFUNCTION, write_callback);
    curl_easy_setopt(curl, CURLOPT_WRITEDATA, (void *)&chunk);
    if (duration > 0) {
      curl_easy_setopt(curl, CURLOPT_TIMEOUT, (long)duration);
      data_cleanup(&chunk);
    }
    res = curl_easy_perform(curl);

    if (res != CURLE_OK) {
      fprintf(stderr, "Request failed: %s\n", curl_easy_strerror(res));
      data_cleanup(&chunk);
    }
  } else {
    curl_easy_cleanup(curl);
    data_cleanup(&chunk);
  }

  if (chunk.size > 0) {
    int is_json = 1;
    if(check_json) {
      char first_char = chunk.data[0];
      char last_char = chunk.data[chunk.size - 1];
      is_json = ((first_char == '{' && last_char == '}') ||
                   (first_char == '[' && last_char == ']'));
    }
    if (!is_json) {
      fprintf(stderr, "Error: expecting a JSON file\n");
      data_cleanup(&chunk);
      return 1;
    }


    if (filepath) {
      FILE *fp = fopen(filepath, "w");
      if (fp) {
        fwrite(chunk.data, 1, chunk.size, fp);
        fclose(fp);
        printf("Saved to: %s\n", filepath);
      } else {
        fprintf(stderr, "Failed to open file for writing: %s\n", filepath);
        data_cleanup(&chunk);
      }
    } else {
      fwrite(chunk.data, 1, chunk.size, stdout);
    }
  }
  curl_global_cleanup();
  data_cleanup(&chunk);
  return 0;
}
