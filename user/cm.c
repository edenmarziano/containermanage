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




// token_helper 
// return 1 if a string token matches the given key otherwise return 0
int 
token_equals(char *json, jsmntok_t *tok, char *s)
{
  if (tok->type != JSMN_STRING)
    return 0;

  int len = tok->end - tok->start;
  if ((int)strlen(s) != len)
    return 0;

  for (int i = 0; i < len; i++) {
    if (json[tok->start + i] != s[i])
      return 0;
  }

  return 1;
}


int
main(int argc, char *argv[])
{
  //char json[] = "{ \"nproc\": 12, \"init\": \"/sh\", \"fs\": \"/c1/\" }";
  char json[512]; // buffer for incoming configuration text
  int total = 0; // number of bytes received so far
  int n;  // result of each read call

  // input reading 
  while(total < sizeof(json) -1)
  {
    // calling read 
    n = read(0, json + total, sizeof(json) - 1 - total);

    if (n < 0) {
      printf("Error reading configuration\n");
      exit(1);
    } else if (n == 0) {
      break; // EOF
    }

    total += n; // update total bytes read

  }
  //check lenght 
  //510 max bytes acceapted 
  if (total == sizeof(json) - 1) {
    printf("Configuration too large\n");
    exit(1);
  }


  if (total == 0) {
    printf("No configuration provided\n");
    exit(1);
  }
  json[total] = '\0'; // null terminate the JSON string

  jsmn_parser parser; //tracks the parser’s position and progress
  jsmntok_t tokens[16]; // 	Stores up to 16 descriptions of JSON pieces
  jsmn_init(&parser); // initialize parser state before parsing
  //int ntokens = jsmn_parse(&parser,json,strlen(json),tokens,16); 
  int ntokens = jsmn_parse(&parser, json, total, tokens, 16);//parse the JSON string and store the tokens in the tokens array
  // check for parsing errors
    if (ntokens < 0) {
        printf("Failed to parse JSON: %d\n", ntokens);
        exit(1);
    }
  printf("Parsed %d tokens\n", ntokens);

  // make sure its an object first 
  if (ntokens < 1 || tokens[0].type != JSMN_OBJECT) {
    printf("Container configuration must be an object\n");
    exit(1);
    }

  // track each feild value token 
  // -1 means not found
  int init_idx = -1;
  int fs_idx = -1;
  int nproc_idx = -1; 

  // flat configuration 
  // find feilds by name 
  for(int i = 1; i +1 < ntokens; i+= 2) {

    //reject nested values and non string keys 
    if(tokens[i].type != JSMN_STRING || (tokens[i+1].type != JSMN_STRING && tokens[i+1].type != JSMN_PRIMITIVE)) {
      printf("Configuration must contain simple key/value pairs\n");
      exit(1);
    }

    if (token_equals(json, &tokens[i], "init")) {
      // rejct duplicates 
      if (init_idx != -1) {
        printf("Duplicate initial program field\n");
        exit(1);
      }
      init_idx = i + 1; // the value token is the next token after the key
    } else if (token_equals(json, &tokens[i], "fs")) {
      // reject duplicates
      if (fs_idx != -1) {
        printf("Duplicate filesystem root field\n");
        exit(1);
      }
      fs_idx = i + 1;
    } else if (token_equals(json, &tokens[i], "nproc")) {
      // reject duplicates
      if (nproc_idx != -1) {
        printf("Duplicate process limit field\n");
        exit(1);
      }
      nproc_idx = i + 1;
    }
  }


  //check it exists 
  if (init_idx == -1 || tokens[init_idx].type != JSMN_STRING) {
    printf("Missing or invalid initial program\n");
    exit(1);
  }

  int len = tokens[init_idx].end - tokens[init_idx].start; // length of the init value
  
  struct container c = {0}; // intialize  all feilds to 0

  //check if to long 
  if (len >= sizeof(c.init)) {
    printf("Initial program path too long\n");
    exit(1);
  }


  for (int i = 0; i < len; i++) {
    c.init[i] = json[tokens[init_idx].start + i]; // copy the init value from the JSON string to the container struct
  }
  c.init[len] = '\0'; // terminate the copied string
  printf("Initial program: %s\n", c.init);


  // extract fs 
  if( fs_idx == -1 || tokens[fs_idx].type != JSMN_STRING ) { // check that fs was found and its value is a string
    printf("Missing or invalid filesystem root\n");
    exit(1);
  }


  len = tokens[fs_idx].end - tokens[fs_idx].start;  // reassign 

  // check if to long
  if (len >= sizeof(c.fs)) {
    printf("Filesystem root path too long\n");
    exit(1);
  }

  for (int i = 0; i < len; i++) {
    c.fs[i] = json[tokens[fs_idx].start + i]; // copy the fs value from the JSON string to the container struct
  }
  c.fs[len] = '\0'; // terminate the copied string
  printf("Filesystem root: %s\n", c.fs);


  //c.nproc = 4; // temp test value 

  // extract nproc 
  if(nproc_idx == -1 || tokens[nproc_idx].type != JSMN_PRIMITIVE) { // check that token 6 exists and is a primitive
    printf("Missing or invalid process limit\n");
    exit(1);
  }

  for (int i = tokens[nproc_idx].start; i < tokens[nproc_idx].end; i++) {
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


  // enter container
  int pid = fork();
  if(pid < 0 )
  {
    printf("error forking container manager\n");
    exit(1);

  }
  else if (pid == 0)
  {

    // child process 
    if (cm_create_and_enter() != 0) {
      printf("FAIL: could not enter container\n");
      exit(1);
    }

    // set root and process limit
    if (cm_setroot(c.fs, strlen(c.fs)) != 0) {
      fprintf(2, "cm: could not set root to %s\n", c.fs);
      exit(1);
    }

    if (cm_maxproc(c.nproc) != 0) {
      fprintf(2, "cm: could not set process limit to %d\n", c.nproc);
      exit(1);
    }

    // execute the initial program
    char *init_argv[] = { c.init, 0 };

    exec(c.init, init_argv);
    fprintf(2, "cm: could not execute %s\n", c.init);
    exit(1);

  }
    int status;
    if (wait(&status) != pid || status != 0) {
      printf("cm: container child failed\n");
      exit(1);
    }




  exit(0);
}


