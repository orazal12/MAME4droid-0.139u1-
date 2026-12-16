/*
 * This file is part of MAME4droid.
 *
 * Copyright (C) 2011 David Valdeita (Seleuco)
 *
 * This program is free software; you can redistribute it and/or modify
 * it under the terms of the GNU General Public License as published by
 * the Free Software Foundation; either version 2 of the License, or
 * (at your option) any later version.
 * This program is distributed in the hope that it will be useful,
 * but WITHOUT ANY WARRANTY; without even the implied warranty of
 * MERCHANTABILITY or FITNESS FOR A PARTICULAR PURPOSE.  See the
 * GNU General Public License for more details.
 *
 * You should have received a copy of the GNU General Public License
 * along with this program; if not, write to the Free Software
 * Foundation, Inc., 675 Mass Ave, Cambridge, MA 02139, USA.
 *
 * In addition, as a special exception, Seleuco
 * gives permission to link the code of this program with
 * the MAME library (or with modified versions of MAME that use the
 * same license as MAME), and distribute linked combinations including
 * the two.  You must obey the GNU General Public License in all
 * respects for all of the code used other than MAME.  If you modify
 * this file, you may extend this exception to your version of the
 * file, but you are not obligated to do so.  If you do not wish to
 * do so, delete this exception statement from your version.
 */

#include <dlfcn.h>
#include <stdint.h>
#include <stdio.h>
#include <string.h>
#include <stdlib.h>
#include <android/log.h>

#include <math.h>

#include <pthread.h>

#include "com_seleuco_mame4droid_Emulator.h"

#define DEBUG 1

//mame4droid funtions
int  (*android_main)(int argc, char **argv)=NULL;
void (*setAudioCallbacks)(void *func1,void *func2,void *func3)= NULL;
void (*setVideoCallbacks)(void *func1,void *func2,void *func3) = NULL;
void (*setPadStatus)(int i, unsigned long pad_status) = NULL;
void (*setGlobalPath)(const char *path) = NULL;

void  (*setMyValue)(int key,int i, int value)=NULL;
int  (*getMyValue)(int key, int i)=NULL;
void  (*setMyValueStr)(int key, int i,const char *value)=NULL;
char *(*getMyValueStr)(int key,int i)=NULL;

void  (*setMyAnalogData)(int i, float v1,float v2)=NULL;

void  (*droid_video_thread)()=NULL;

int (*netplayInit)(const char *value, int i, int j)=NULL;
void (*setNetplayCallbacks)(void *func1) = NULL;

void (*setSAFCallbacks)(void *func1,void *func2,void *func3,void *func4) = NULL;

/* Callbacks to Android */
jmethodID android_dumpVideo;
jmethodID android_changeVideo;
jmethodID android_openAudio;
jmethodID android_dumpAudio;
jmethodID android_closeAudio;
jmethodID android_netplayWarn;
jmethodID android_safOpenFile;
jmethodID android_safReadDir;
jmethodID android_safGetNextDirEntry;
jmethodID android_safCloseDir;

static JavaVM *jVM = NULL;
static void *libdl = NULL;
static jclass cEmulator = NULL;

static jobject videoBuffer=NULL;//es un ByteBuffer wrappeando el buffer de video en la libreria 

static jbyteArray jbaAudioBuffer = NULL;

static jobject audioBuffer=NULL;
static unsigned char audioByteBuffer[882 * 2 * 2 * 10];

static pthread_t main_tid;

/* Returns the JNIEnv for the current thread, or NULL if unavailable.
   Does not attach detached threads to the VM. */
static JNIEnv *getEnv(void)
{
    JNIEnv *env = NULL;
    if(jVM != NULL && (*jVM)->GetEnv(jVM, (void**) &env, JNI_VERSION_1_4) != JNI_OK)
        return NULL;
    return env;
}

/* Clears a pending Java exception (if any). Returns 1 if one was cleared. */
static int clearException(JNIEnv *env, const char *where)
{
    if(env != NULL && (*env)->ExceptionCheck(env))
    {
        (*env)->ExceptionClear(env);
        __android_log_print(ANDROID_LOG_ERROR, "MAME2118-jni", "Java exception cleared in %s", where);
        return 1;
    }
    return 0;
}


static void load_lib(const char *str)
{
    char str2[256];

    if(libdl!=NULL)
        return;

    if(str==NULL || snprintf(str2, sizeof str2, "%s/libMAME2118.so", str) >= (int)sizeof str2)
    {
        __android_log_print(ANDROID_LOG_ERROR, "MAME2118-jni", "Invalid library path");
        return;
    }

//#ifdef DEBUG
    __android_log_print(ANDROID_LOG_DEBUG, "MAME2118-jni", "Attempting to load %s\n", str2);
//#endif

    libdl = dlopen(str2, RTLD_NOW);
    if(!libdl)
    {
        __android_log_print(ANDROID_LOG_ERROR, "MAME2118-jni", "Unable to load libMAME2118.so: %s\n", dlerror());
        return;
    }

    android_main = dlsym(libdl, "android_main");
     __android_log_print(ANDROID_LOG_DEBUG, "MAME2118-jni","android_main %d\n", android_main!=NULL);

    setVideoCallbacks = dlsym(libdl, "setVideoCallbacks");
     __android_log_print(ANDROID_LOG_DEBUG, "MAME2118-jni","setVideoCallbacks %d\n", setVideoCallbacks!=NULL);

    setAudioCallbacks = dlsym(libdl, "setAudioCallbacks");    
     __android_log_print(ANDROID_LOG_DEBUG, "MAME2118-jni","setAudioCallbacks %d\n", setAudioCallbacks!=NULL);

    setPadStatus = dlsym(libdl, "setPadStatus");
     __android_log_print(ANDROID_LOG_DEBUG, "MAME2118-jni","setPadStatus %d\n", setPadStatus!=NULL);

    setGlobalPath = dlsym(libdl, "setGlobalPath"); 
     __android_log_print(ANDROID_LOG_DEBUG, "MAME2118-jni","setGlobalPath %d\n", setGlobalPath!=NULL);

    setMyValue = dlsym(libdl, "setMyValue"); 
     __android_log_print(ANDROID_LOG_DEBUG, "MAME2118-jni","setMyValue %d\n",setMyValue!=NULL);

    getMyValue = dlsym(libdl, "getMyValue"); 
     __android_log_print(ANDROID_LOG_DEBUG, "MAME2118-jni","getMyValue %d\n", getMyValue!=NULL);

    setMyValueStr = dlsym(libdl, "setMyValueStr"); 
     __android_log_print(ANDROID_LOG_DEBUG, "MAME2118-jni","setMyValueStr %d\n",setMyValueStr!=NULL);

    getMyValueStr = dlsym(libdl, "getMyValueStr"); 
     __android_log_print(ANDROID_LOG_DEBUG, "MAME2118-jni","getMyValueStr %d\n", getMyValueStr!=NULL);

    setMyAnalogData = dlsym(libdl, "setMyAnalogData"); 
     __android_log_print(ANDROID_LOG_DEBUG, "MAME2118-jni","setMyAnalogData %d\n", setMyAnalogData!=NULL);
    
    droid_video_thread = dlsym(libdl, "droid_ios_video_thread"); 
    __android_log_print(ANDROID_LOG_DEBUG, "MAME2118-jni","droid_ios_video_thread %d\n", droid_video_thread!=NULL);

    netplayInit = dlsym(libdl, "netplayInit"); 
     __android_log_print(ANDROID_LOG_DEBUG, "MAME2118-jni","netplayInit %d\n", netplayInit!=NULL);
    
    setNetplayCallbacks = dlsym(libdl, "setNetplayCallbacks");
     __android_log_print(ANDROID_LOG_DEBUG, "MAME2118-jni","setNetplayCallbacks %d\n", setNetplayCallbacks!=NULL);

    setSAFCallbacks = dlsym(libdl, "setSAFCallbacks");
    __android_log_print(ANDROID_LOG_DEBUG, "MAME2118-jni","setSAFCallbacks %d\n", setSAFCallbacks!=NULL);

    if(android_main==NULL || setVideoCallbacks==NULL || setAudioCallbacks==NULL || setGlobalPath==NULL)
    {
        __android_log_print(ANDROID_LOG_ERROR, "MAME2118-jni", "Missing essential symbols in libMAME2118.so, refusing to load core");
        dlclose(libdl);
        libdl = NULL;
        android_main = NULL; setVideoCallbacks = NULL; setAudioCallbacks = NULL; setGlobalPath = NULL;
        setPadStatus = NULL; setMyValue = NULL; getMyValue = NULL; setMyValueStr = NULL;
        getMyValueStr = NULL; setMyAnalogData = NULL; droid_video_thread = NULL;
        netplayInit = NULL; setNetplayCallbacks = NULL; setSAFCallbacks = NULL;
    }
}

void myJNI_initVideo(void *buffer, int width, int height, int pitch)
{
    JNIEnv *env = getEnv();
    jobject tmp;
    int64_t size;
#ifdef DEBUG
    __android_log_print(ANDROID_LOG_DEBUG, "MAME2118-jni", "initVideo");
#endif
    if(env==NULL || buffer==NULL || width<=0 || height<=0 || pitch<=0 || width>16384 || height>16384 || pitch>65536)
    {
        __android_log_print(ANDROID_LOG_ERROR, "MAME2118-jni", "initVideo: invalid env/buffer/dimensions");
        return;
    }
    size = (int64_t)width * height * pitch;
    tmp = (*env)->NewDirectByteBuffer(env, buffer, size);
    if(tmp==NULL)
    {
        clearException(env, "initVideo NewDirectByteBuffer");
        __android_log_print(ANDROID_LOG_ERROR, "MAME2118-jni", "yikes, unable to initialize video buffer");
        videoBuffer = NULL;
        return;
    }
    if(videoBuffer!=NULL)
        (*env)->DeleteGlobalRef(env, videoBuffer);
    videoBuffer = (jobject)(*env)->NewGlobalRef(env, tmp);
    (*env)->DeleteLocalRef(env, tmp);
    if(!videoBuffer)
    {
        clearException(env, "initVideo NewGlobalRef");
        __android_log_print(ANDROID_LOG_ERROR, "MAME2118-jni", "yikes, unable to initialize video buffer");
    }
}

void myJNI_dumpVideo()
{
    JNIEnv *env = getEnv();
    if(env==NULL || videoBuffer==NULL)
        return;
   (*env)->CallStaticVoidMethod(env, cEmulator,  android_dumpVideo, videoBuffer);
   clearException(env, "dumpVideo");
}

void myJNI_changeVideo(int newWidth, int newHeight,int newVisWidth, int newVisHeight)
{
    JNIEnv *env = getEnv();
    if(env==NULL)
        return;
    (*env)->CallStaticVoidMethod(env, cEmulator, android_changeVideo, (jint)newWidth,(jint)newHeight,(jint)newVisWidth,(jint)newVisHeight);
    clearException(env, "changeVideo");
}

void myJNI_closeAudio()
{
    JNIEnv *env = getEnv();
    if(env==NULL)
        return;
    (*env)->CallStaticVoidMethod(env, cEmulator, android_closeAudio);
    clearException(env, "closeAudio");
}

void myJNI_openAudio(int rate, int stereo)
{
    JNIEnv *env = getEnv();
    if(env==NULL)
        return;
    (*env)->CallStaticVoidMethod(env, cEmulator, android_openAudio, (jint)rate,(jboolean)stereo);
    clearException(env, "openAudio");
}

void myJNI_dumpAudio(void *buffer, int size)
{
    JNIEnv *env = getEnv();
    jobject tmp;
    if(env==NULL || buffer==NULL || size<0 || size>882*2*2*10)
    {
        if(env!=NULL)
            __android_log_print(ANDROID_LOG_ERROR, "MAME2118-jni", "dumpAudio: invalid env/buffer/size %d", size);
        return;
    }

    if(jbaAudioBuffer==NULL)
    {
        jbyteArray global;
        tmp = (*env)->NewByteArray(env, 882*2*2*10);
        if(tmp==NULL)
        {
            clearException(env, "dumpAudio NewByteArray");
            return;
        }
        global = (jbyteArray)(*env)->NewGlobalRef(env, tmp);
        (*env)->DeleteLocalRef(env, tmp);
        if(global==NULL)
        {
            clearException(env, "dumpAudio NewGlobalRef");
            return;
        }
        jbaAudioBuffer = global;
    }

    (*env)->SetByteArrayRegion(env, jbaAudioBuffer, 0, size, (jbyte *)buffer);
    if(clearException(env, "dumpAudio SetByteArrayRegion"))
        return;

    (*env)->CallStaticVoidMethod(env, cEmulator, android_dumpAudio,jbaAudioBuffer,(jint)size);
    clearException(env, "dumpAudio");
}

/*
The global/local distinction affects both lifetime and scope. A global is usable from any thread, using that thread’s JNIEnv*, and is valid until an explicit call to DeleteGlobalRef(). A local is only usable from the thread it was originally handed to, and is valid until either an explicit call to DeleteLocalRef() or, more commonly, until you return from your native method. When a native method returns, all local references are automatically deleted.
*/

void myJNI_netplayWarn(char *msg)
{
    JNIEnv *env = getEnv();
    int attached  = 0;

#ifdef DEBUG
    __android_log_print(ANDROID_LOG_DEBUG, "MAME2118-jni", "netplayWarn");
#endif
    if(msg!=NULL)
    {
        __android_log_print(ANDROID_LOG_DEBUG, "MAME2118-jni", "netplayWarn %s\n",msg);
        if(env==NULL)
        {
            attached  = 1;
            if((*jVM)->AttachCurrentThread(jVM,(void *) &env, NULL)!=JNI_OK || env==NULL)
                return;
        }

        {
            jstring jstrBuf = (*env)->NewStringUTF(env, msg);
            if(jstrBuf!=NULL)
            {
                (*env)->CallStaticVoidMethod(env, cEmulator, android_netplayWarn, jstrBuf);
                (*env)->DeleteLocalRef(env, jstrBuf);
            }
            clearException(env, "netplayWarn");
        }

        if(attached)
            (*jVM)->DetachCurrentThread(jVM);
    }
}

int myJNI_safOpenFile(char *pathName,char *mode)
{
    JNIEnv *env = getEnv();
    int attached  = 0;
    jint ret = -1;
    jstring jstrBuf1 = NULL;
    jstring jstrBuf2 = NULL;

    if(pathName==NULL || mode==NULL)
        return -1;

    if(env==NULL)
    {
        attached  = 1;
        if((*jVM)->AttachCurrentThread(jVM,(void *) &env, NULL)!=JNI_OK || env==NULL)
            return -1;
    }

    jstrBuf1 = (*env)->NewStringUTF(env, pathName);
    jstrBuf2 = (*env)->NewStringUTF(env, mode);
    if(jstrBuf1!=NULL && jstrBuf2!=NULL)
        ret =(*env)->CallStaticIntMethod(env, cEmulator, android_safOpenFile, jstrBuf1,jstrBuf2);
    if(jstrBuf1!=NULL)
        (*env)->DeleteLocalRef(env, jstrBuf1);
    if(jstrBuf2!=NULL)
        (*env)->DeleteLocalRef(env, jstrBuf2);
    if(clearException(env, "safOpenFile"))
        ret = -1;

    if(attached)
        (*jVM)->DetachCurrentThread(jVM);

    return ret;
}

int myJNI_safReadDir(char *dirName, int reload)
{
    JNIEnv *env = getEnv();
    int attached  = 0;
    jint ret = 0;
    jstring jstrBuf = NULL;

    if(dirName==NULL)
        return 0;

    if(env==NULL)
    {
        attached  = 1;
        if((*jVM)->AttachCurrentThread(jVM,(void *) &env, NULL)!=JNI_OK || env==NULL)
            return 0;
    }

    jstrBuf = (*env)->NewStringUTF(env, dirName);
    if(jstrBuf!=NULL)
        ret =(*env)->CallStaticIntMethod(env, cEmulator, android_safReadDir, jstrBuf, reload);
    if(jstrBuf!=NULL)
        (*env)->DeleteLocalRef(env, jstrBuf);
    if(clearException(env, "safReadDir"))
        ret = 0;

    if(attached)
        (*jVM)->DetachCurrentThread(jVM);

    return ret;
}

char *myJNI_safGetNextDirEntry(int id)
{
    JNIEnv *env = getEnv();
    int attached  = 0;
    char *str = NULL;
    jstring ret = NULL;
    int exc;

    if(id==0)
        return NULL;

    if(env==NULL)
    {
        attached  = 1;
        if((*jVM)->AttachCurrentThread(jVM,(void *) &env, NULL)!=JNI_OK || env==NULL)
            return NULL;
    }

    ret =(*env)->CallStaticObjectMethod(env, cEmulator, android_safGetNextDirEntry, id);
    exc = clearException(env, "safGetNextDirEntry");

    if(ret!=NULL && !exc)
    {
        char *tmp = (char *) (*env)->GetStringUTFChars(env, ret, 0);
        if(tmp!=NULL)
        {
            str = (char*)malloc(strlen(tmp)+1);
            if(str!=NULL)
                strcpy(str,tmp);
            (*env)->ReleaseStringUTFChars(env, ret, tmp);
        }
        else
            clearException(env, "safGetNextDirEntry GetStringUTFChars");
    }

    if(ret!=NULL)
        (*env)->DeleteLocalRef(env, ret);

    if(attached)
        (*jVM)->DetachCurrentThread(jVM);

    return str;
}

void myJNI_safCloseDir(int id)
{
    JNIEnv *env = getEnv();
    int attached  = 0;

    if(id==0)
        return;

    if(env==NULL)
    {
        attached  = 1;
        if((*jVM)->AttachCurrentThread(jVM,(void *) &env, NULL)!=JNI_OK || env==NULL)
            return;
    }

    (*env)->CallStaticVoidMethod(env, cEmulator, android_safCloseDir, id);
    clearException(env, "safCloseDir");

    if(attached)
        (*jVM)->DetachCurrentThread(jVM);
}

int JNI_OnLoad(JavaVM* vm, void* reserved)
{
    JNIEnv *env;
    jVM = vm;

#ifdef DEBUG
    __android_log_print(ANDROID_LOG_DEBUG, "MAME2118-jni", "JNI_OnLoad called");
#endif

    if((*vm)->GetEnv(vm, (void**) &env, JNI_VERSION_1_4) != JNI_OK)
    {
        __android_log_print(ANDROID_LOG_ERROR, "MAME2118-jni", "Failed to get the environment using GetEnv()");
        return -1;
    }
    
    cEmulator = (*env)->FindClass (env, "com/seleuco/mame4droid/Emulator"); 

    if(cEmulator==NULL)
    {
        __android_log_print(ANDROID_LOG_ERROR, "MAME2118-jni", "Failed to find class com.seleuco.mame4droid.Emulator");
        clearException(env, "FindClass Emulator");
        return -1;
    } 

    {
        jclass localRef = cEmulator;
        cEmulator = (jclass) (*env)->NewGlobalRef(env, localRef);
        (*env)->DeleteLocalRef(env, localRef);
        if(cEmulator==NULL)
        {
            clearException(env, "NewGlobalRef Emulator");
            __android_log_print(ANDROID_LOG_ERROR, "MAME2118-jni", "Failed to create global ref to Emulator class");
            return -1;
        }
    }

    android_dumpVideo = (*env)->GetStaticMethodID(env,cEmulator,"bitblt","(Ljava/nio/ByteBuffer;)V");
    
    if(android_dumpVideo==NULL)
    {
        __android_log_print(ANDROID_LOG_ERROR, "MAME2118-jni", "Failed to find method bitblt");
        clearException(env, "GetStaticMethodID");
        if(cEmulator!=NULL) { (*env)->DeleteGlobalRef(env, cEmulator); cEmulator = NULL; }
        return -1;
    }

    android_changeVideo= (*env)->GetStaticMethodID(env,cEmulator,"changeVideo","(IIII)V");
    
    if(android_changeVideo==NULL)
    {
        __android_log_print(ANDROID_LOG_ERROR, "MAME2118-jni", "Failed to find method changeVideo");
        clearException(env, "GetStaticMethodID");
        if(cEmulator!=NULL) { (*env)->DeleteGlobalRef(env, cEmulator); cEmulator = NULL; }
        return -1;
    }

    //android_dumpAudio = (*env)->GetStaticMethodID(env,cEmulator,"writeAudio","(Ljava/nio/ByteBuffer;I)V");
    android_dumpAudio = (*env)->GetStaticMethodID(env,cEmulator,"writeAudio","([BI)V");

    if(android_dumpAudio==NULL)
    {
        __android_log_print(ANDROID_LOG_ERROR, "MAME2118-jni", "Failed to find method writeAudio");
        clearException(env, "GetStaticMethodID");
        if(cEmulator!=NULL) { (*env)->DeleteGlobalRef(env, cEmulator); cEmulator = NULL; }
        return -1;
    }

    android_openAudio = (*env)->GetStaticMethodID(env,cEmulator,"initAudio","(IZ)V");

    if(android_openAudio==NULL)
    {
        __android_log_print(ANDROID_LOG_ERROR, "MAME2118-jni", "Failed to find method openAudio");
        clearException(env, "GetStaticMethodID");
        if(cEmulator!=NULL) { (*env)->DeleteGlobalRef(env, cEmulator); cEmulator = NULL; }
        return -1;
    }

    android_closeAudio = (*env)->GetStaticMethodID(env,cEmulator,"endAudio","()V");

    if(android_closeAudio==NULL)
    {
        __android_log_print(ANDROID_LOG_ERROR, "MAME2118-jni", "Failed to find method closeAudio");
        clearException(env, "GetStaticMethodID");
        if(cEmulator!=NULL) { (*env)->DeleteGlobalRef(env, cEmulator); cEmulator = NULL; }
        return -1;
    }

    android_netplayWarn = (*env)->GetStaticMethodID(env,cEmulator,"netplayWarn","(Ljava/lang/String;)V");

    if(android_netplayWarn==NULL)
    {
        __android_log_print(ANDROID_LOG_ERROR, "MAME2118-jni", "Failed to find method netplayWarn");
        clearException(env, "GetStaticMethodID");
        if(cEmulator!=NULL) { (*env)->DeleteGlobalRef(env, cEmulator); cEmulator = NULL; }
        return -1;
    }

    android_safOpenFile = (*env)->GetStaticMethodID(env,cEmulator,"safOpenFile","(Ljava/lang/String;Ljava/lang/String;)I");

    if(android_safOpenFile==NULL)
    {
        __android_log_print(ANDROID_LOG_ERROR, "MAME2118-jni", "Failed to find method safOpenFile");
        clearException(env, "GetStaticMethodID");
        if(cEmulator!=NULL) { (*env)->DeleteGlobalRef(env, cEmulator); cEmulator = NULL; }
        return -1;
    }

    android_safReadDir = (*env)->GetStaticMethodID(env,cEmulator,"safReadDir","(Ljava/lang/String;I)I");

    if(android_safReadDir==NULL)
    {
        __android_log_print(ANDROID_LOG_ERROR, "MAME2118-jni", "Failed to find method safReadDir");
        clearException(env, "GetStaticMethodID");
        if(cEmulator!=NULL) { (*env)->DeleteGlobalRef(env, cEmulator); cEmulator = NULL; }
        return -1;
    }

    android_safGetNextDirEntry = (*env)->GetStaticMethodID(env,cEmulator,"safGetNextDirEntry","(I)Ljava/lang/String;");

    if(android_safGetNextDirEntry==NULL)
    {
        __android_log_print(ANDROID_LOG_ERROR, "MAME2118-jni", "Failed to find method safGetNextDirEntry");
        clearException(env, "GetStaticMethodID");
        if(cEmulator!=NULL) { (*env)->DeleteGlobalRef(env, cEmulator); cEmulator = NULL; }
        return -1;
    }

    android_safCloseDir = (*env)->GetStaticMethodID(env,cEmulator,"safCloseDir","(I)V");

    if(android_safCloseDir==NULL)
    {
        __android_log_print(ANDROID_LOG_ERROR, "MAME2118-jni", "Failed to find method safCloseDir");
        clearException(env, "GetStaticMethodID");
        if(cEmulator!=NULL) { (*env)->DeleteGlobalRef(env, cEmulator); cEmulator = NULL; }
        return -1;
    }

    return JNI_VERSION_1_4;
}


void* app_Thread_Start(void* args)
{
    if(android_main!=NULL)
        android_main(0, NULL);
    return NULL;
}

JNIEXPORT void JNICALL Java_com_seleuco_mame4droid_Emulator_init
  (JNIEnv *env, jclass c,  jstring s1, jstring s2)
{
    __android_log_print(ANDROID_LOG_INFO, "MAME2118-jni", "init");

    const char *str1 = (s1!=NULL) ? (*env)->GetStringUTFChars(env, s1, 0) : NULL;

    if(str1!=NULL)
        load_lib(str1);

    if(str1!=NULL)
        (*env)->ReleaseStringUTFChars(env, s1, str1);

    if(libdl==NULL)
    {
        __android_log_print(ANDROID_LOG_ERROR, "MAME2118-jni", "Core library not loaded, init aborted");
        return;
    }
    
    __android_log_print(ANDROID_LOG_INFO, "MAME2118-jni","calling setVideoCallbacks");
    if(setVideoCallbacks!=NULL)
        setVideoCallbacks(&myJNI_initVideo,&myJNI_dumpVideo,&myJNI_changeVideo);   

    __android_log_print(ANDROID_LOG_INFO, "MAME2118-jni","calling setAudioCallbacks");
    if(setAudioCallbacks!=NULL)
       setAudioCallbacks(&myJNI_openAudio,&myJNI_dumpAudio,&myJNI_closeAudio);

    __android_log_print(ANDROID_LOG_INFO, "MAME2118-jni","calling setNetplayCallbacks");
    if(setNetplayCallbacks!=NULL)
        setNetplayCallbacks(&myJNI_netplayWarn);

    __android_log_print(ANDROID_LOG_INFO, "MAME2118-jni","calling setSAFCallbacks");
    if(setSAFCallbacks!=NULL)
        setSAFCallbacks(&myJNI_safOpenFile,&myJNI_safReadDir,&myJNI_safGetNextDirEntry,&myJNI_safCloseDir);

    const char *str2 = (s2!=NULL) ? (*env)->GetStringUTFChars(env, s2, 0) : NULL;

    __android_log_print(ANDROID_LOG_INFO, "MAME2118-jni", "path %s", str2!=NULL?str2:"(null)");

    if(setGlobalPath!=NULL && str2!=NULL)
        setGlobalPath(str2);

    if(str2!=NULL)
        (*env)->ReleaseStringUTFChars(env, s2, str2);

    //int i = pthread_create(&main_tid, NULL, app_Thread_Start, NULL);

    //if(i!=0)__android_log_print(ANDROID_LOG_ERROR, "MAME2118-jni", "Error setting creating pthread %d",i);	
    //struct sched_param    param;
    //param.sched_priority = 63;
    //param.sched_priority = 46;
    //param.sched_priority = 100;
    /*  
    if(pthread_setschedparam(main_tid, SCHED_RR, &param) != 0)
    {
        __android_log_print(ANDROID_LOG_ERROR, "MAME2118-jni", "Error setting pthread priority");
        return;
    }
    */  
}

JNIEXPORT void JNICALL Java_com_seleuco_mame4droid_Emulator_setPadData
  (JNIEnv *env, jclass c, jint i,  jlong jl)
{
    //long 	jlong 	signed 64 bits ??? valdria con un jint
    //__android_log_print(ANDROID_LOG_INFO, "MAME2118-jni", "setPadData");

    unsigned long l = (unsigned long)jl;

    if(setPadStatus!=NULL)
       setPadStatus(i,l);
    else
      __android_log_print(ANDROID_LOG_WARN, "MAME2118-jni", "error no setPadStatus!");
}

JNIEXPORT void JNICALL Java_com_seleuco_mame4droid_Emulator_setAnalogData
  (JNIEnv *env, jclass c, jint i, jfloat v1, jfloat v2)
{
    if(setMyAnalogData!=NULL)
       setMyAnalogData(i,v1,v2);
    else
      __android_log_print(ANDROID_LOG_WARN, "MAME2118-jni", "error no setMyAnalogData!");
}

JNIEXPORT jint JNICALL Java_com_seleuco_mame4droid_Emulator_getValue
  (JNIEnv *env, jclass c, jint key, jint i)
{
#ifdef DEBUG
   // __android_log_print(ANDROID_LOG_DEBUG, "MAME2118-jni", "getValue %d",key);
#endif
      if(getMyValue!=NULL)
         return getMyValue(key,i);
      else 
      {
         __android_log_print(ANDROID_LOG_WARN, "MAME2118-jni", "error no getMyValue!");
         return -1;
      }
}

JNIEXPORT void JNICALL Java_com_seleuco_mame4droid_Emulator_setValue
  (JNIEnv *env, jclass c, jint key, jint i, jint value)
{
#ifdef DEBUG
    //__android_log_print(ANDROID_LOG_DEBUG, "MAME2118-jni", "setValue %d,%d=%d",key,i,value);
#endif
    if(setMyValue!=NULL)
      setMyValue(key,i,value);
    else
      __android_log_print(ANDROID_LOG_WARN, "MAME2118-jni", "error no setMyValue!");
}

JNIEXPORT jstring JNICALL Java_com_seleuco_mame4droid_Emulator_getValueStr
  (JNIEnv *env, jclass c, jint key, jint i)
{
#ifdef DEBUG
   // __android_log_print(ANDROID_LOG_DEBUG, "MAME2118-jni", "getValueStr %d",key);
#endif
      if(getMyValueStr!=NULL)
      {
         const char * r =  getMyValueStr(key,i);
         if(r==NULL) return NULL;
         return (*env)->NewStringUTF(env,r);
      }
      else 
      {
         __android_log_print(ANDROID_LOG_WARN, "MAME2118-jni", "error no getMyValueStr!");
         return NULL;
      }
}

JNIEXPORT void JNICALL Java_com_seleuco_mame4droid_Emulator_setValueStr
  (JNIEnv *env, jclass c, jint key, jint i, jstring s1)
{
    if(setMyValueStr!=NULL)
    {
       const char *value = (s1!=NULL) ? (*env)->GetStringUTFChars(env, s1, 0) : NULL;
       if(value!=NULL)
       {
#ifdef DEBUG
    __android_log_print(ANDROID_LOG_DEBUG, "MAME2118-jni", "setValueStr %d,%d=%s",key,i,value);
#endif
          setMyValueStr(key,i,value);
          (*env)->ReleaseStringUTFChars(env, s1, value);
       }
    }
    else
      __android_log_print(ANDROID_LOG_WARN, "MAME2118-jni", "error no setMyValueStr!");
}

JNIEXPORT void JNICALL Java_com_seleuco_mame4droid_Emulator_runT
  (JNIEnv *env, jclass c){
#ifdef DEBUG
    __android_log_print(ANDROID_LOG_DEBUG, "MAME2118-jni", "runThread");
#endif
    if(android_main!=NULL)
       android_main(0, NULL);  
    else
       __android_log_print(ANDROID_LOG_WARN, "MAME2118-jni", "error no android main!");
}

JNIEXPORT void JNICALL Java_com_seleuco_mame4droid_Emulator_runVideoT
  (JNIEnv *env, jclass c){
#ifdef DEBUG
    __android_log_print(ANDROID_LOG_DEBUG, "MAME2118-jni", "runVideoThread");
#endif
    if(droid_video_thread!=NULL)        
       droid_video_thread();
    else
      __android_log_print(ANDROID_LOG_WARN, "MAME2118-jni", "error no droid_video_thread!");
}

JNIEXPORT jint JNICALL Java_com_seleuco_mame4droid_Emulator_netplayInit
  (JNIEnv *env, jclass c, jstring addr, jint port, jint join){
#ifdef DEBUG
    __android_log_print(ANDROID_LOG_DEBUG, "MAME2118-jni", "netplayInit");
#endif
    int res = -1;
    if(netplayInit!=NULL)
    {
        const char *str = NULL;
        if(addr!=NULL)
           str = (*env)->GetStringUTFChars(env, addr, 0);
        if(addr!=NULL && str==NULL)
        {
            clearException(env, "netplayInit GetStringUTFChars");
            return -1;
        }
        res = netplayInit(str,port,join);
        if(addr!=NULL)
           (*env)->ReleaseStringUTFChars(env, addr, str);
    }
    else
      __android_log_print(ANDROID_LOG_WARN, "MAME2118-jni", "error no netplayInit!");
    return res;
}






