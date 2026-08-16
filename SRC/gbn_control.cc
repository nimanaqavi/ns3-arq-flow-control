/*
 * Go-Back-N ARQ Protocol Simulation
 * Author: Nima_naqavi
 */

#include "ns3/core-module.h"
#include "ns3/network-module.h"
#include "ns3/point-to-point-module.h"
#include "ns3/applications-module.h"
#include "ns3/internet-module.h"
#include <iostream>

using namespace ns3;

NS_LOG_COMPONENT_DEFINE ("Go_back_N_simulation");

class GbnHeader : public Header 
{
public:
    GbnHeader () : seq_no (0), is_ack_flag (0) {}
    
    void SetSeq (uint32_t s) { seq_no = s; }
    uint32_t GetSeq () const { return seq_no; }
    
    void SetAckFlag (bool ack) { is_ack_flag = ack; }
    bool CheckIfAck () const { return is_ack_flag; }

    static TypeId GetTypeId (void) {
        static TypeId tid = TypeId ("ns3::GbnHeader").SetParent<Header> ().AddConstructor<GbnHeader> ();
        return tid;
    }
    
    virtual TypeId GetInstanceTypeId (void) const { 
        return GetTypeId (); 
    }
    
    virtual uint32_t GetSerializedSize (void) const { 
        return sizeof(seq_no) + 1; 
    }
    
    virtual void Serialize (Buffer::Iterator start) const { 
        start.WriteHtonU32 (seq_no); 
        start.WriteU8 (is_ack_flag); 
    }
    
    virtual uint32_t Deserialize (Buffer::Iterator start) { 
        seq_no = start.ReadNtohU32 (); 
        is_ack_flag = start.ReadU8 (); 
        return GetSerializedSize (); 
    }
    
    virtual void Print (std::ostream &os) const { 
        os << "SQ:" << seq_no << " ACK:" << is_ack_flag; 
    }
    
private:
    uint32_t seq_no; 
    uint8_t is_ack_flag;
};

class GbnSender : public Application 
{
public:
    GbnSender () : is_running (false), win_size (4), base_seq (0), next_seq (0), total_pkts (10000) {}
    
    void InitApp (Ptr<Socket> sock, Address addr, uint32_t w_size) { 
        my_sock = sock; 
        target_addr = addr; 
        win_size = w_size; 
    }

protected:
    virtual void StartApplication (void) { 
        is_running = true; 
        my_sock->Connect (target_addr); 
        my_sock->SetRecvCallback (MakeCallback (&GbnSender::ProcessAck, this)); 
        SendBasteHa (); 
    }
    
    virtual void StopApplication (void) { 
        is_running = false; 
        if (t_event.IsPending ()) {
            t_event.Cancel (); 
        }
    }

private:
    void SendBasteHa () {
        if (!is_running) return;
        
        // ta zamani ke panjare por nashede beferest
        while (next_seq < base_seq + win_size && next_seq < total_pkts) {
            Ptr<Packet> p = Create<Packet> (1000); // 1KB packet
            GbnHeader h; 
            h.SetSeq (next_seq); 
            h.SetAckFlag (false); 
            p->AddHeader (h);
            
            my_sock->Send (p);
            std::cout << ">>> [Sender] Packet Sent: " << next_seq << std::endl;
            
            if (base_seq == next_seq) {
                StartMyTimer ();
            }
            next_seq++;
        }
    }
    
    void StartMyTimer () {
        if (t_event.IsPending ()) {
            t_event.Cancel ();
        }
        t_event = Simulator::Schedule (Seconds (0.2), &GbnSender::TimeoutHandler, this);
    }
    
    void TimeoutHandler () {
        std::cout << "!!! [Sender] Timeout! Rollback to base: " << base_seq << std::endl;
        next_seq = base_seq; // rollback
        StartMyTimer (); 
        SendBasteHa ();
    }
    
    void ProcessAck (Ptr<Socket> sock) {
        Ptr<Packet> p;
        while ((p = sock->Recv ())) {
            GbnHeader h; 
            p->RemoveHeader (h);
            
            if (h.CheckIfAck ()) {
                uint32_t ack_val = h.GetSeq ();
                std::cout << "<<< [Sender] ACK Received for: " << ack_val << std::endl;
                
                if (ack_val >= base_seq) {
                    base_seq = ack_val + 1;
                    
                    // agar hame ack ha umadan timer ro beband
                    if (base_seq == next_seq) {
                        t_event.Cancel ();
                    } 
                    else {
                        StartMyTimer ();

}
                    SendBasteHa ();
                }
            }
        }
    }
    
    Ptr<Socket> my_sock; 
    Address target_addr; 
    bool is_running; 
    uint32_t win_size; 
    uint32_t base_seq; 
    uint32_t next_seq; 
    uint32_t total_pkts; 
    EventId t_event;
};

class GbnReceiver : public Application 
{
public:
    GbnReceiver () : expect_seq (0) {}
    
    void InitApp (Ptr<Socket> sock) { 
        rec_sock = sock; 
    }

protected:
    virtual void StartApplication (void) { 
        rec_sock->Listen (); 
        rec_sock->SetRecvCallback (MakeCallback (&GbnReceiver::GetPacket, this)); 
    }

private:
    void GetPacket (Ptr<Socket> sock) {
        Ptr<Packet> p; 
        Address from_addr;
        
        while ((p = sock->RecvFrom (from_addr))) {
            GbnHeader h; 
            p->RemoveHeader (h);
            uint32_t sq = h.GetSeq ();
            
            if (sq == expect_seq) {
                std::cout << "--- [Receiver] Packet Received: " << sq << std::endl;
                ReplyAck (sock, from_addr, expect_seq);
                expect_seq++;
            } 
            else if (expect_seq > 0) {
                // out of order daryaft shode, ack ghabli ro befrest
                ReplyAck (sock, from_addr, expect_seq - 1);
            }
        }
    }
    
    void ReplyAck (Ptr<Socket> sock, Address to, uint32_t sq) {
        Ptr<Packet> rep = Create<Packet> (10); 
        GbnHeader h; 
        h.SetSeq (sq); 
        h.SetAckFlag (true); 
        rep->AddHeader (h);
        
        sock->SendTo (rep, 0, to);
        std::cout << "+++ [Receiver] ACK Sent: " << sq << std::endl;
    }
    
    Ptr<Socket> rec_sock; 
    uint32_t expect_seq;
};

int main (int argc, char *argv[])
{
    double err_rate = 0.00001; 
    std::string p_delay = "10ms"; 
    uint32_t w_size = 4; // andaze panjare GBN
    
    CommandLine cmd; 
    cmd.AddValue ("ber", "Bit Error Rate", err_rate); 
    cmd.AddValue ("delay", "Delay kable ertebati", p_delay); 
    cmd.AddValue ("windowSize", "Window Size", w_size); 
    cmd.Parse (argc, argv);
    
    NodeContainer nds; 
    nds.Create (2);
    
    PointToPointHelper p2p; 
    p2p.SetDeviceAttribute ("DataRate", StringValue ("1Mbps")); 
    p2p.SetChannelAttribute ("Delay", StringValue (p_delay));
    
    NetDeviceContainer devs = p2p.Install (nds);
    
    // tanzimat error
    Ptr<RateErrorModel> error_mod = CreateObject<RateErrorModel> (); 
    error_mod->SetAttribute ("ErrorRate", DoubleValue (err_rate)); 
    error_mod->SetAttribute ("ErrorUnit", StringValue ("ERROR_UNIT_BIT"));
    devs.Get (1)->SetAttribute ("ReceiveErrorModel", PointerValue (error_mod));
    
    InternetStackHelper int_stack; 
    int_stack.Install (nds);
    
    Ipv4AddressHelper ipv4; 
    ipv4.SetBase ("10.1.1.0", "255.255.255.0"); 
    Ipv4InterfaceContainer ifaces = ipv4.Assign (devs);
    
    // setup sender
    Ptr<Socket> s_sock = Socket::CreateSocket (nds.Get (0), TypeId::LookupByName ("ns3::UdpSocketFactory"));
    Ptr<GbnSender> s_app = CreateObject<GbnSender> (); 
    s_app->InitApp (s_sock, InetSocketAddress (ifaces.GetAddress (1), 9), w_size);
    nds.Get (0)->AddApplication (s_app); 
    s_app->SetStartTime (Seconds (1.0)); 
    s_app->SetStopTime (Seconds (15.0));
    
    // setup receiver
    Ptr<Socket> r_sock = Socket::CreateSocket (nds.Get (1), TypeId::LookupByName ("ns3::UdpSocketFactory"));
    InetSocketAddress loc_bind = InetSocketAddress (Ipv4Address::GetAny (), 9); 
    r_sock->Bind (loc_bind);
    Ptr<GbnReceiver> r_app = CreateObject<GbnReceiver> (); 
    r_app->InitApp (r_sock);
    nds.Get (1)->AddApplication (r_app); 
    r_app->SetStartTime (Seconds (0.5)); 
    r_app->SetStopTime (Seconds (15.0));
    
    Simulator::Stop (Seconds (16.0)); 
    Simulator::Run (); 
    Simulator::Destroy ();
    
    return 0;
}