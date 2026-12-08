#include <stddef.h>
#include <stdio.h>
#include <stdlib.h>
#include <sys/types.h>
#include <sys/wait.h>
#include <unistd.h>

#define MAX_RESPONSE 2

int main() {
  char response[MAX_RESPONSE];
  printf("You need to start your http server. Would you like to start the "
         "server now?\n");
  printf("Enter y or n: ");

  if (fgets(response, MAX_RESPONSE, stdin) == NULL)
    return EXIT_FAILURE;

  while (response[0] != 'y' && response[0] != 'n') {
    printf("Enter y or n: ");
    if (fgets(response, MAX_RESPONSE, stdin) == NULL)
      return EXIT_FAILURE;
  }

  if (response[0] == 'n') {
    printf("Exiting omweso game...\n");
    return EXIT_SUCCESS;
  }

  printf("Starting server...\n");
  pid_t pid = fork();
  if (pid == 0) {
    execl("./bin/http_server", "http_server", NULL);
    perror("execl failed");
    exit(EXIT_FAILURE);
  } else if (pid > 0) {
    waitpid(pid, NULL, 0);
  } else {
    perror("fork failed");
    exit(EXIT_FAILURE);
  }
}
