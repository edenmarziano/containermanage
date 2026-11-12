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
  int len = tokens[2].end - tokens[2].start; // length of the init value
  struct container c = {0}; // intialize  all feilds to 0
  c.nproc = 4; // temp test value 
  printf("Container manager started\n");
  printf("Process limit: %d\n", c.nproc);
  printf("Raw JSON: %s\n", json); // print the raw JSON string
  exit(0);
}


