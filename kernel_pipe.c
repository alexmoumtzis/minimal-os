
#include "util.h"
#include "tinyos.h"
#include "kernel_streams.h"
#include "kernel_sched.h"
#include "kernel_dev.h"
#include "kernel_cc.h"
#include "kernel_pipe.h"


static file_ops Reader_fops = {
  .Open =NULL ,
  .Read = pipe_read,
  .Write = disable_write,
  .Close = pipe_reader_close
};

static file_ops writer_fops = {
  .Open = NULL,
  .Read = disable_read ,
  .Write = pipe_write,
  .Close = pipe_writer_close
};



int sys_Pipe(pipe_t* pipe)
{	
	
	Fid_t *fid=(Fid_t*)xmalloc(2*sizeof(fid)); //Fid_t fid[0]=R,fid[1]=W;

	FCB** fcb=(FCB**)xmalloc(2*sizeof(FCB)); // FCB* fcb[0]=R,fcb[1]=W;
	fcb[0]=NULL;
	fcb[1]=NULL;

	if(!FCB_reserve( 2, fid, fcb ))
		return -1; /*No fcbs left */

	//update the read,write fid of pipe
	pipe->read = fid[0];
	pipe->write = fid[1];


	pipe_cb* picb = xmalloc(sizeof(pipe_cb));

	/*Initialize pipe control block */

	picb->reader = fcb[0];
	picb->writer = fcb[1];  

	picb->has_space = COND_INIT;
	picb->has_data = COND_INIT;

	picb->w_position = 0;
	picb->r_position = 0;

	picb->size_left = PIPE_BUFFER_SIZE;

	/*Initialize the fcb's attributes: */

	fcb[0]->streamfunc = &Reader_fops;
	fcb[1]->streamfunc = &writer_fops;

	fcb[0]->streamobj = picb;
	fcb[1]->streamobj = picb;
	//no need to increase refcount of the above fcbs , because it is increased in the FCB_reserve function.


	return 0;
}


int pipe_write(void* pipecb_t,const char *buf , unsigned int size)
{
    pipe_cb* picb = (pipe_cb*) pipecb_t ; // cast to pipe control block

    if(picb==NULL || picb->writer==NULL||picb->reader==NULL){
		return -1;
	}

	int written_bytes;

	/*block in condition variable, until there is at least 1 free space to write while reader end is not closed 
	since size_left ==0 means the buffer is full*/
	while(picb->size_left == 0 && picb->reader != NULL )
		kernel_wait( &(picb->has_space),SCHED_PIPE);

	//check if reader or writer ends are closed.
	if(!picb->reader || !picb->writer)
		return -1;


	//to be here, there is free remaining space to write and both ends are open.
	for( written_bytes = 0 ; written_bytes < picb->size_left ; written_bytes++ ){

		//fprintf(stderr, "WrittenBites:%d\n",written_bytes );

		//check if 'size' amount of bytes have been written.
		if(written_bytes == size)
			break;

		picb->BUFFER[picb->w_position] = buf[written_bytes];
		picb->w_position = (picb->w_position + 1) % PIPE_BUFFER_SIZE; /* next write position - 
		%ensures that the write position wraps around when it reaches the end of the buffer.*/

		picb->size_left--;
	}

	/*Wake up reader threads, if they are waiting for data to be written. */
	kernel_broadcast(&picb->has_data);

	return written_bytes;


}



int pipe_read(void* pipecb_t, char *buf, unsigned int size){

	pipe_cb* pipeCb=(pipe_cb*)pipecb_t;

	if(pipeCb==NULL || pipeCb->reader==NULL){
		return -1;
	}

	int read_bytes; // total bytes read from the pipe.

	//if remaining space is buffer size , then the pipe is empty!We have no bytes to read.
	/*Sleep until remaining space <buffer size or the writer end close*/
	while(pipeCb->size_left == PIPE_BUFFER_SIZE && pipeCb->writer != NULL)
		kernel_wait( &pipeCb->has_data , SCHED_PIPE);

	if(pipeCb->size_left == PIPE_BUFFER_SIZE) // means that writer is null
		return 0; //there are no bytes to read, and writer end is closed.

	int bytes_to_read;

	bytes_to_read = PIPE_BUFFER_SIZE - pipeCb->size_left;

	for(read_bytes = 0 ; read_bytes < bytes_to_read ; read_bytes++){

		//Check if we have read 'size' amount of bytes: 
		if(read_bytes == size)
			break;

		buf[read_bytes] = pipeCb->BUFFER[pipeCb->r_position];
		pipeCb->r_position = (pipeCb->r_position + 1)% PIPE_BUFFER_SIZE; // next read position.
		//modulo PIPE_BUFFER_SIZE is used again for circular buffer
		pipeCb->size_left++;
	}

	/*wake up all writer threads, if they wait space to be free */
	kernel_broadcast(&pipeCb->has_space);

	return read_bytes;
}

int pipe_writer_close(void* _pipecb)
{
	pipe_cb* pipeCb = (pipe_cb*) (_pipecb);

	if(pipeCb == NULL)  	
	   return -1;

	pipeCb-> writer = NULL;	/*If writer end close,make the writer attribute null */

	//if reader end is also closed, then the pipe is useless, so free it
	if(!pipeCb->reader)
		free(pipeCb);

	return 0;
}

int pipe_reader_close(void* _pipecb)
{
    pipe_cb* pipeCb = (pipe_cb*) (_pipecb);

    if(pipeCb == NULL)  	
	   return -1; 

	/*If reader end close,make the reader attribute null */
	pipeCb->reader = NULL;

	//if writer end is also closed, then the pipe is useless, so free it
	if(!pipeCb->writer)
		free(pipeCb);

	return 0;


}

/*Reader End of pipe cannot write in the buffer! Return error */
int disable_write(void* pipecb_t,const char *buf , unsigned int n)
{
	return -1;
}


/*Writer End of pipe cannot read from the buffer! Return error  */
int disable_read(void* pipecb_t, char* buf , unsigned int n)
{
	return -1;
}


