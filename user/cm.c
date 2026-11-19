#include "kernel/types.h"
#include "kernel/stat.h"
#include "user/user.h"
#include "jsmn.h" // parser 

//container config
struct container {
  char init[128]; // initial program’s path
  char fs[128]; // filesystem root
  int nproc; // process limit
};


int
main(int argc, char *argv[])
{
  char json[] = "{ \"init\": \"/sh\", \"fs\": \"/c1/\", \"nproc\": 4 }";
  jsmn_parser parser; //tracks the parser’s position and progress
  jsmntok_t tokens[16]; // 	Stores up to 16 descriptions of JSON pieces
  jsmn_init(&parser); // initialize parser state before parsing
  int ntokens = jsmn_parse(&parser,json,strlen(json),tokens,16); //parse the JSON string and store the tokens in the tokens array
  // check for parsing errors
    if (ntokens < 0) {
        printf("Failed to parse JSON: %d\n", ntokens);
        exit(1);
    }
  printf("Parsed %d tokens\n", ntokens);

  //check it exists 
  if (ntokens < 3 || tokens[2].type != JSMN_STRING) {
    printf("Missing or invalid initial program\n");
    exit(1);
  }

  int len = tokens[2].end - tokens[2].start; // length of the init value
  
  struct container c = {0}; // intialize  all feilds to 0

  //check if to long 
  if (len >= sizeof(c.init)) {
    printf("Initial program path too long\n");
    exit(1);
  }


  for (int i = 0; i < len; i++) {
    c.init[i] = json[tokens[2].start + i]; // copy the init value from the JSON string to the container struct
  }
  c.init[len] = '\0'; // terminate the copied string
  printf("Initial program: %s\n", c.init);


  // extract fs 
  if( ntokens < 5 || tokens[4].type != JSMN_STRING ) { // check if string  and that 5 tokens exist 
    printf("Missing or invalid filesystem root\n");
    exit(1);
  }


  len = tokens[4].end - tokens[4].start;  // reassign 

  // check if to long
  if (len >= sizeof(c.fs)) {
    printf("Filesystem root path too long\n");
    exit(1);
  }

  for (int i = 0; i < len; i++) {
    c.fs[i] = json[tokens[4].start + i]; // copy the fs value from the JSON string to the container struct
  }
  c.fs[len] = '\0'; // terminate the copied string
  printf("Filesystem root: %s\n", c.fs);


  //c.nproc = 4; // temp test value 

  // extract nproc 
  if(ntokens < 7 || tokens[6].type != JSMN_PRIMITIVE) { // check that token 6 exists and is a primitive
    printf("Missing or invalid process limit\n");
    exit(1);
  }

  for (int i = tokens[6].start; i < tokens[6].end; i++) {
    if (json[i] < '0' || json[i] > '9') { // check if the character is a digit
      printf("Process limit must contain only digits\n");
      exit(1);
    }
    int digit = json[i] - '0';

    // prevent execding the max signed 32 bit integer 
    if (c.nproc > (2147483647 - digit) / 10) {
      printf("Process limit too large\n");
      exit(1);
    }

    c.nproc = c.nproc * 10 + digit; // accumulate the value of nproc

  }

  // reject 0 
  if (c.nproc == 0) {
    printf("Process limit must be greater than zero\n");
    exit(1);
  }

  printf("Container manager started\n");
  printf("Process limit: %d\n", c.nproc);
  printf("Raw JSON: %s\n", json); // print the raw JSON string
  exit(0);
}


