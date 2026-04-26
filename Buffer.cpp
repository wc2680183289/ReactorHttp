//#define _GNU_SOURCE
#include "Buffer.h"
#include <stdio.h>
#include <stdlib.h>
#include <sys/uio.h>
#include <string.h>
#include <unistd.h>
#include <strings.h>
#include <sys/socket.h>

Buffer::Buffer(int size,int maxSize):m_capacity(size),m_maxCapacity(maxSize)
{
    m_data = (char*)malloc(size);
    bzero(m_data, size);
}

Buffer::~Buffer()
{
    if (m_data != nullptr)
    {
        free(m_data);
    }
}

void Buffer::extendRoom(int size)
{
    // 1. 内存够用 - 不需要扩容
    if (writeableSize() >= size)
    {
        return;
    }
    // 2. 内存需要合并才够用 - 不需要扩容
    // 剩余的可写的内存 + 已读的内存 > size
    else if (m_readPos + writeableSize() >= size)
    {
        // 得到未读的内存大小
        int readable = readableSize();
        // 移动内存
        memcpy(m_data, m_data + m_readPos, readable);
        // 更新位置
        m_readPos = 0;
        m_writePos = readable;
        return;
    }
    //// 3. 内存不够用 - 扩容
    //else
    //{
    //    void* temp = realloc(m_data, m_capacity + size);
    //    if (temp == NULL)
    //    {
    //        return; // 失败了
    //    }
    //    memset((char*)temp + m_capacity, 0, size);
    //    // 更新数据
    //    m_data = static_cast<char*>(temp);
    //    m_capacity += size;
    //}
    int newCapacity = m_capacity * 2;
    while (newCapacity < m_capacity + size)
    {
        newCapacity *= 2;
    }
    if (newCapacity > m_maxCapacity)
    {
        newCapacity = m_maxCapacity;
    }
    if (newCapacity <= m_capacity)
    {
        return;
    }
    void* temp = realloc(m_data, newCapacity);
    if (temp == nullptr)
    {
        return;
    }
    m_data = static_cast<char*>(temp);
    memset(m_data + m_capacity, 0, newCapacity - m_capacity);
    m_capacity = newCapacity;
}

int Buffer::appendString(const char* data, int size)
{
    if (data == nullptr || size <= 0)
    {
        return -1;
    }
    // 扩容
    extendRoom(size);
    if (writeableSize() < size)
    {
        return -2;
    }
    // 数据拷贝
    memcpy(m_data + m_writePos, data, size);
    m_writePos += size;
    return 0;
}

int Buffer::appendString(const char* data)
{
    int size = strlen(data);
    int ret = appendString(data, size);
    return ret;
}

int Buffer::appendString(const string data)
{
    int ret = appendString(data.data());
    return ret;
}

int Buffer::socketRead(int fd)
{
    // read/recv/readv
    struct iovec vec[2];
    // 初始化数组元素
    int writeable = writeableSize();
    vec[0].iov_base = m_data + m_writePos;
    vec[0].iov_len = writeable;
    char* tmpbuf = (char*)malloc(40960);
    vec[1].iov_base = tmpbuf;
    vec[1].iov_len = 40960;
    int result = readv(fd, vec, 2);
    if (result == -1)
    {
        free(tmpbuf);
        return -1;
    }
    else if (result <= writeable)
    {
        m_writePos += result;
        free(tmpbuf);
        return result;
    }
    else
    {
        m_writePos = m_capacity;
        int ret = appendString(tmpbuf, result - writeable);
        free(tmpbuf);
        if (ret == -2)return -2;
        return result;
    }
}

char* Buffer::findCRLF()
{
    char* ptr = (char*)memmem(m_data + m_readPos, readableSize(), "\r\n", 2);
    return ptr;
}

int Buffer::sendData(int socket)
{
    // 判断有无数据
    int readable = readableSize();
    if (readable > 0)
    {
        int count = send(socket, m_data + m_readPos, readable, MSG_NOSIGNAL);
        if (count > 0)
        {
            m_readPos += count;
            //usleep(1);
        }
        return count;
    }
    return 0;
}

