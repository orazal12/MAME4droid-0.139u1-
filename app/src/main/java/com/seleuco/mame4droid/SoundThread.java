/*
 * This file is part of MAME4droid.
 *
 * Copyright (C) 2015 David Valdeita (Seleuco)
 *
 * This program is free software; you can redistribute it and/or modify
 * it under the terms of the GNU General Public License as published by
 * the Free Software Foundation; either version 2 of the License, or
 * (at your option) any later version.
 *
 * This program is distributed in the hope that it will be useful,
 * but WITHOUT ANY WARRANTY; without even the implied warranty of
 * MERCHANTABILITY or FITNESS FOR A PARTICULAR PURPOSE. See the GNU
 * General Public License for more details.
 *
 * You should have received a copy of the GNU General Public License
 * along with this program; if not, see <http://www.gnu.org/licenses>.
 *
 * Linking MAME4droid statically or dynamically with other modules is
 * making a combined work based on MAME4droid. Thus, the terms and
 * conditions of the GNU General Public License cover the whole
 * combination.
 *
 * In addition, as a special exception, the copyright holders of MAME4droid
 * give you permission to combine MAME4droid with free software programs
 * or libraries that are released under the GNU LGPL and with code included
 * in the standard release of MAME under the MAME License (or modified
 * versions of such code, with unchanged license). You may copy and
 * distribute such a system following the terms of the GNU GPL for MAME4droid
 * and the licenses of the other code concerned, provided that you include
 * the source code of that other code when and as the GNU GPL requires
 * distribution of source code.
 *
 * Note that people who make modified versions of MAME4idroid are not
 * obligated to grant this special exception for their modified versions; it
 * is their choice whether to do so. The GNU General Public License
 * gives permission to release a modified version without this exception;
 * this exception also makes it possible to release a modified version
 * which carries forward this exception.
 *
 * MAME4droid is dual-licensed: Alternatively, you can license MAME4droid
 * under a MAME license, as set out in http://mamedev.org/
 */

package com.seleuco.mame4droid;

import android.media.AudioTrack;

public class SoundThread implements Runnable {

    protected Thread t = null;
    protected volatile AudioTrack audioTrack;

    byte[] buff;
    int buff_size;

    private final byte[][] buffers = new byte[2][];
    private final int[] sizes = new int[2];
    private final boolean[] ready = new boolean[2];
    private final boolean[] reading = new boolean[2];
    private int writeIndex = 0;

    public void setAudioTrack(AudioTrack audioTrack) {
        this.audioTrack = audioTrack;
    }

    public SoundThread() {
        // Size: (44100/30fps) * bytesize * stereo * (2 buffers)
        int len = 1470 * 2 * 2 * 2;
        buffers[0] = new byte[len];
        buffers[1] = new byte[len];
        buff = buffers[0];
        buff_size = 0;
        t = new Thread(this, "sound-Thread");
        t.start();
    }

    @Override
    public void run() {

        while (true) {
            byte[] data;
            int sz;
            int idx;
            AudioTrack track;

            synchronized (this) {
                while (!ready[0] && !ready[1]) {
                    try {
                        wait();
                    } catch (InterruptedException e) {
                        // keep waiting for samples
                    }
                }
                idx = ready[0] ? 0 : 1;
                ready[idx] = false;
                reading[idx] = true;
                data = buffers[idx];
                sz = sizes[idx];
                track = audioTrack;
            }

            if (track != null && sz > 0) {
                track.write(data, 0, sz);
            }

            synchronized (this) {
                reading[idx] = false;
            }
        }
    }

    synchronized public void writeSample(byte[] b, int size) {

        if (b == null || size <= 0)
            return;
        int n = Math.min(size, buffers[0].length);

        int idx = -1;
        for (int k = 0; k < 2; k++) {
            int cand = (writeIndex + k) % 2;
            if (!ready[cand] && !reading[cand]) {
                idx = cand;
                break;
            }
        }
        if (idx == -1) {
            // Both slots busy: drop the queued (unread) chunk, never overwrite
            // the buffer the consumer is currently writing out.
            for (int k = 0; k < 2; k++) {
                int cand = (writeIndex + k) % 2;
                if (ready[cand] && !reading[cand]) {
                    idx = cand;
                    break;
                }
            }
        }
        if (idx == -1)
            return;

        System.arraycopy(b, 0, buffers[idx], 0, n);
        sizes[idx] = n;
        ready[idx] = true;
        buff = buffers[idx];
        buff_size = n;
        writeIndex = (idx + 1) % 2;
        notify();
    }

}
