/*
 * victim.c - the victim enclave (a modified Keystone "hello" example).
 *
 * Blocks on getchar() to give the attacker time to run modify_data.ko, then
 * prints the data buffer that the attack overwrites.
 */
#include <stdio.h>

int main()
{
  getchar();
  char data[100] = "Goodbye!";
  printf("%s\n", data);
  return 0;
}
